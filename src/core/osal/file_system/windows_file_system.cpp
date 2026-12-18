#include "osal/file_system/windows_file_system.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "osal/win32_result.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {
// Internal helper for RAII handle management, hidden in anonymous namespace
class scoped_win32_handle {
public:
  explicit scoped_win32_handle(HANDLE raw_handle) :
    handle(raw_handle) {}

  ~scoped_win32_handle() {
    if (handle != INVALID_HANDLE_VALUE && handle != nullptr) {
      CloseHandle(handle);
    }
  }

  HANDLE get() const { return handle; }
  bool is_valid() const { return handle != INVALID_HANDLE_VALUE; }

private:
  HANDLE handle;
};

// Internal helper to convert engine UTF-8 strings to Windows UTF-16 strings
std::wstring utf8_to_utf16(std::string_view utf8_str) {
  if (utf8_str.empty()) return {};

  int size_needed = MultiByteToWideChar(CP_UTF8, 0, utf8_str.data(), static_cast<int>(utf8_str.size()), nullptr, 0);
  std::wstring result(size_needed, 0);
  MultiByteToWideChar(CP_UTF8, 0, utf8_str.data(), static_cast<int>(utf8_str.size()), result.data(), size_needed);

  return result;
}

// Internal helper to convert Windows UTF-16 strings to engine UTF-8 strings
std::string utf16_to_utf8(std::wstring_view utf16_str) {
  if (utf16_str.empty()) return {};

  int size_needed = WideCharToMultiByte(CP_UTF8, 0, utf16_str.data(), static_cast<int>(utf16_str.size()), nullptr, 0, nullptr, nullptr);
  std::string result(size_needed, 0);
  WideCharToMultiByte(CP_UTF8, 0, utf16_str.data(), static_cast<int>(utf16_str.size()), result.data(), size_needed, nullptr, nullptr);

  return result;
}

// RAII wrapper for FindFirstFile handles, which must be closed with FindClose (not CloseHandle)
class scoped_find_handle {
public:
  explicit scoped_find_handle(HANDLE raw_handle) :
    handle(raw_handle) {}

  ~scoped_find_handle() {
    if (handle != INVALID_HANDLE_VALUE) {
      FindClose(handle);
    }
  }

  HANDLE get() const { return handle; }

private:
  HANDLE handle;
};
} // anonymous namespace

Result<std::filesystem::path> WindowsFileSystem::resolve(std::string_view virtual_path) const {
  auto delim_pos = virtual_path.find("://");

  if (delim_pos == std::string_view::npos) {
    return std::filesystem::path(virtual_path);
  }

  std::string prefix = std::string(virtual_path.substr(0, delim_pos));
  std::string_view relative_path = virtual_path.substr(delim_pos + 3);

  if (auto it = mount_points.find(prefix); it != mount_points.end()) {
    if (relative_path.empty()) {
      return it->second;
    }
    return it->second / relative_path;
  }

  return mole::fail("No mount point for prefix: " + prefix);
}

std::filesystem::path WindowsFileSystem::get_executable_dir() const {
  std::vector<wchar_t> buffer(MAX_PATH);
  while (true) {
    DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0) {
      return std::filesystem::current_path();
    }
    if (length < buffer.size()) {
      std::filesystem::path exe_path(buffer.data());
      return exe_path.parent_path();
    }
    buffer.resize(buffer.size() * 2);
  }
}

WindowsFileSystem::WindowsFileSystem() {
  std::filesystem::path exe_dir = get_executable_dir();
  mount_points["exe"] = std::filesystem::absolute(exe_dir);
}

void WindowsFileSystem::mount(std::string_view prefix, const std::filesystem::path& physical_path) {
  mount_points[std::string(prefix)] = std::filesystem::absolute(physical_path);
}

Result<void> WindowsFileSystem::mount_from_virtual(std::string_view prefix, std::string_view virtual_path) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "mounting '{}' from {}", prefix, virtual_path);
  mount_points[std::string(prefix)] = std::filesystem::absolute(resolved);
  return ok();
}

Result<std::vector<uint8_t>> WindowsFileSystem::read_bytes(std::string_view path) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(path), "{}", path);

  std::wstring wpath = utf8_to_utf16(resolved.string());

  scoped_win32_handle file(CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));

  if (!file.is_valid()) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to open file for reading: {}", resolved.string()));
  }

  LARGE_INTEGER file_size;
  if (!GetFileSizeEx(file.get(), &file_size)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to get file size: {}", resolved.string()));
  }

  if (file_size.QuadPart > UINT32_MAX) {
    return fail("File too large for single-pass read: " + resolved.string());
  }

  std::vector<uint8_t> buffer;
  buffer.resize(static_cast<size_t>(file_size.QuadPart));

  DWORD bytes_read = 0;
  if (!ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &bytes_read, nullptr)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to read file contents: {}", resolved.string()));
  }

  if (bytes_read != buffer.size()) {
    return fail("Read fewer bytes than expected from: " + resolved.string());
  }

  return buffer;
}

Result<void> WindowsFileSystem::write_bytes(std::string_view path, const std::vector<uint8_t>& data) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(path), "{}", path);

  std::wstring wpath = utf8_to_utf16(resolved.string());

  scoped_win32_handle file(CreateFileW(wpath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));

  if (!file.is_valid()) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to open file for writing: {}", resolved.string()));
  }

  if (data.size() > UINT32_MAX) {
    return fail("Data too large for single-pass write: " + resolved.string());
  }

  DWORD bytes_written = 0;
  if (!WriteFile(file.get(), data.data(), static_cast<DWORD>(data.size()), &bytes_written, nullptr)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to write to file: {}", resolved.string()));
  }

  if (bytes_written != data.size()) {
    return fail("Wrote fewer bytes than expected to: " + resolved.string());
  }

  return ok();
}

Result<std::vector<uint8_t>> WindowsFileSystem::read_chunk(std::string_view path, uint64_t offset, uint64_t size) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(path), "{}", path);

  std::wstring wpath = utf8_to_utf16(resolved.string());

  scoped_win32_handle file(CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr));

  if (!file.is_valid()) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to open file for chunk reading: {}", resolved.string()));
  }

  // Windows ReadFile takes a DWORD (32-bit unsigned int) for the number of bytes to read
  if (size > UINT32_MAX) {
    return fail("Chunk size too large for single-pass read: " + resolved.string());
  }

  // Seek to the specified offset
  LARGE_INTEGER li_offset;
  li_offset.QuadPart = static_cast<LONGLONG>(offset);
  if (!SetFilePointerEx(file.get(), li_offset, nullptr, FILE_BEGIN)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to seek to offset in file: {}", resolved.string()));
  }

  std::vector<uint8_t> buffer;
  // If size is 0, we can return empty buffer early
  if (size == 0) {
    return buffer;
  }

  buffer.resize(static_cast<size_t>(size));

  DWORD bytes_read = 0;
  if (!ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &bytes_read, nullptr)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to read chunk from file: {}", resolved.string()));
  }

  // If we read past the end of the file, shrink the buffer to the actual bytes read
  if (bytes_read != buffer.size()) {
    buffer.resize(bytes_read);
  }

  return buffer;
}

Result<void> WindowsFileSystem::remove(std::string_view virtual_path) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  DWORD attributes = GetFileAttributesW(wpath.c_str());

  if (attributes == INVALID_FILE_ATTRIBUTES) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to remove, path does not exist: {}", resolved.string()));
  }

  if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
    if (!RemoveDirectoryW(wpath.c_str())) {
      DWORD error = GetLastError();
      return win32_fail(error, std::format("Failed to remove directory: {}", resolved.string()));
    }
  } else {
    if (attributes & FILE_ATTRIBUTE_READONLY) {
      SetFileAttributesW(wpath.c_str(), attributes & ~static_cast<DWORD>(FILE_ATTRIBUTE_READONLY));
    }
    if (!DeleteFileW(wpath.c_str())) {
      DWORD error = GetLastError();
      return win32_fail(error, std::format("Failed to delete file: {}", resolved.string()));
    }
  }

  return ok();
}

Result<void> WindowsFileSystem::make_file(std::string_view virtual_path) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());

  scoped_win32_handle file(CreateFileW(wpath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));

  if (!file.is_valid()) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to create file: {}", resolved.string()));
  }

  return ok();
}

Result<void> WindowsFileSystem::rename(std::string_view from_virtual_path, std::string_view to_virtual_path) {
  MOLE_TRY_ASSIGN(std::filesystem::path from, resolve(from_virtual_path), "{}", from_virtual_path);
  MOLE_TRY_ASSIGN(std::filesystem::path to, resolve(to_virtual_path), "{}", to_virtual_path);

  // No MOVEFILE_REPLACE_EXISTING (an existing destination fails) and no MOVEFILE_COPY_ALLOWED (same volume only)
  if (!MoveFileExW(from.wstring().c_str(), to.wstring().c_str(), 0)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to rename '{}' to '{}'", from.string(), to.string()));
  }

  return ok();
}

Result<void> WindowsFileSystem::make_dirs(std::string_view virtual_path) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  // The error_code overload never throws; it reports an existing directory as success
  std::error_code error;
  std::filesystem::create_directories(resolved, error);
  if (error) {
    return fail(std::format("Failed to create directory '{}': {}", resolved.string(), error.message()));
  }

  return ok();
}

Result<bool> WindowsFileSystem::exists(std::string_view virtual_path) const {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  DWORD attributes = GetFileAttributesW(wpath.c_str());

  return (attributes != INVALID_FILE_ATTRIBUTES);
}

Result<bool> WindowsFileSystem::is_file(std::string_view virtual_path) const {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  DWORD attributes = GetFileAttributesW(wpath.c_str());

  if (attributes == INVALID_FILE_ATTRIBUTES) {
    return false;
  }

  return (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

Result<bool> WindowsFileSystem::is_dir(std::string_view virtual_path) const {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  DWORD attributes = GetFileAttributesW(wpath.c_str());

  if (attributes == INVALID_FILE_ATTRIBUTES) {
    return false;
  }

  return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

Result<std::vector<DirEntry>> WindowsFileSystem::list_dir(std::string_view virtual_path) const {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(virtual_path), "{}", virtual_path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  DWORD attributes = GetFileAttributesW(wpath.c_str());
  if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
    return fail("Not a directory: " + resolved.string());
  }

  std::wstring pattern = wpath;
  if (!pattern.empty() && pattern.back() != L'\\' && pattern.back() != L'/') pattern.push_back(L'\\');
  pattern.push_back(L'*');

  std::vector<DirEntry> entries;
  WIN32_FIND_DATAW data;
  scoped_find_handle find(FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH));
  if (find.get() == INVALID_HANDLE_VALUE) {
    DWORD error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND) return entries;
    return win32_fail(error, std::format("Failed to list directory: {}", resolved.string()));
  }

  do {
    std::wstring_view wname = data.cFileName;
    if (wname == L"." || wname == L"..") continue;

    EDirEntryType type = EDirEntryType::FILE;
    if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      type = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? EDirEntryType::LINK : EDirEntryType::DIRECTORY;
    }

    uint64_t size = type == EDirEntryType::FILE ? (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow : 0;
    uint64_t write_time = (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;

    entries.push_back(DirEntry{
      .name = utf16_to_utf8(wname),
      .type = type,
      .size = size,
      .last_write_time = write_time
    });
  } while (FindNextFileW(find.get(), &data));

  DWORD error = GetLastError();
  if (error != ERROR_NO_MORE_FILES) {
    return win32_fail(error, std::format("Failed to list directory: {}", resolved.string()));
  }

  return entries;
}

Result<uint64_t> WindowsFileSystem::get_file_size(std::string_view path) const {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, resolve(path), "{}", path);

  std::wstring wpath = utf8_to_utf16(resolved.string());
  WIN32_FILE_ATTRIBUTE_DATA file_info;

  if (!GetFileAttributesExW(wpath.c_str(), GetFileExInfoStandard, &file_info)) {
    DWORD error = GetLastError();
    return win32_fail(error, std::format("Failed to get file attributes: {}", resolved.string()));
  }

  LARGE_INTEGER size;
  size.HighPart = file_info.nFileSizeHigh;
  size.LowPart = file_info.nFileSizeLow;

  return static_cast<uint64_t>(size.QuadPart);
}

} // mole
