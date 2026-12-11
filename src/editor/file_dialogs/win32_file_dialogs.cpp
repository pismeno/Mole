#include "win32_file_dialogs.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include "utils/failure.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

using Microsoft::WRL::ComPtr;

/**
 * @brief Creates a failure "<what>: HRESULT 0x........" whose origin frame is the caller's location.
 */
Failure hr_fail(HRESULT hr, std::string_view what, std::source_location loc = std::source_location::current()) {
  return mole::fail(std::format("{}: HRESULT 0x{:08X}", what, static_cast<uint32_t>(hr)), loc);
}

std::wstring utf8_to_utf16(std::string_view utf8_str) {
  if (utf8_str.empty()) return {};

  int size_needed = MultiByteToWideChar(CP_UTF8, 0, utf8_str.data(), static_cast<int>(utf8_str.size()), nullptr, 0);
  std::wstring result(size_needed, 0);
  MultiByteToWideChar(CP_UTF8, 0, utf8_str.data(), static_cast<int>(utf8_str.size()), result.data(), size_needed);

  return result;
}

struct CoTaskMemDeleter {
  void operator()(wchar_t* ptr) const { CoTaskMemFree(ptr); }
};

/**
 * @brief Filter specs for IFileDialog::SetFileTypes. `specs` points into `names` and `patterns`, so this must stay
 * alive until the dialog's Show returns. Moving it is fine: a moved vector keeps its element addresses.
 */
struct FilterSpecs {
  std::vector<std::wstring> names;
  std::vector<std::wstring> patterns;
  std::vector<COMDLG_FILTERSPEC> specs;
};

FilterSpecs build_filter_specs(const std::vector<FileDialogFilter>& filters) {
  FilterSpecs result;
  result.names.reserve(filters.size());
  result.patterns.reserve(filters.size());
  result.specs.reserve(filters.size());

  for (const FileDialogFilter& filter : filters) {
    std::wstring pattern;
    for (const std::string& extension : filter.extensions) {
      if (!pattern.empty()) pattern += L';';
      pattern += L"*." + utf8_to_utf16(extension);
    }
    if (pattern.empty()) pattern = L"*.*";

    result.names.push_back(utf8_to_utf16(filter.name));
    result.patterns.push_back(std::move(pattern));
  }

  for (size_t i = 0; i < result.names.size(); ++i) {
    result.specs.push_back(COMDLG_FILTERSPEC{
      .pszName = result.names[i].c_str(),
      .pszSpec = result.patterns[i].c_str()
    });
  }

  return result;
}

Result<void> configure(IFileDialog* dialog, const FileDialogOptions& options, std::span<const COMDLG_FILTERSPEC> file_types, FILEOPENDIALOGOPTIONS extra_flags) {
  FILEOPENDIALOGOPTIONS flags = 0;
  HRESULT hr = dialog->GetOptions(&flags);
  if (FAILED(hr)) return hr_fail(hr, "IFileDialog::GetOptions");

  hr = dialog->SetOptions(flags | FOS_FORCEFILESYSTEM | extra_flags);
  if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetOptions");

  if (!options.title.empty()) {
    std::wstring title = utf8_to_utf16(options.title);
    hr = dialog->SetTitle(title.c_str());
    if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetTitle");
  }

  // A missing or empty default location is the documented normal case: the dialog just opens in its own default folder.
  std::error_code ec;
  if (!options.default_location.empty() && std::filesystem::is_directory(options.default_location, ec)) {
    std::wstring folder_path = std::filesystem::absolute(options.default_location, ec).wstring();
    ComPtr<IShellItem> folder;
    hr = SHCreateItemFromParsingName(folder_path.c_str(), nullptr, IID_PPV_ARGS(&folder));
    if (FAILED(hr)) return hr_fail(hr, std::format("SHCreateItemFromParsingName({})", options.default_location.string()));

    hr = dialog->SetFolder(folder.Get());
    if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetFolder");
  }

  if (!file_types.empty()) {
    hr = dialog->SetFileTypes(static_cast<UINT>(file_types.size()), file_types.data());
    if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetFileTypes");
  }

  return mole::ok();
}

Result<std::optional<std::filesystem::path>> show_and_get_path(IFileDialog* dialog, HWND owner) {
  // Show runs its own modal message loop. The GLFW window still gets its messages (resize, focus), but no editor frames
  // are rendered until it returns. That's expected.
  HRESULT hr = dialog->Show(owner);
  if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return std::optional<std::filesystem::path>();
  if (FAILED(hr)) return hr_fail(hr, "IFileDialog::Show");

  ComPtr<IShellItem> item;
  hr = dialog->GetResult(&item);
  if (FAILED(hr)) return hr_fail(hr, "IFileDialog::GetResult");

  PWSTR raw_path = nullptr;
  hr = item->GetDisplayName(SIGDN_FILESYSPATH, &raw_path);
  std::unique_ptr<wchar_t, CoTaskMemDeleter> path_string(raw_path);
  if (FAILED(hr)) return hr_fail(hr, "IShellItem::GetDisplayName");

  return std::optional<std::filesystem::path>(std::filesystem::path(path_string.get()));
}

} // anonymous namespace

Win32FileDialogs::Win32FileDialogs(void* owner_window) :
  owner_window(owner_window) {}

Win32FileDialogs::~Win32FileDialogs() {
  if (com_initialized) CoUninitialize();
}

Result<std::unique_ptr<Win32FileDialogs>> Win32FileDialogs::create(void* owner_window) {
  auto dialogs = std::unique_ptr<Win32FileDialogs>(new Win32FileDialogs(owner_window));

  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (hr == RPC_E_CHANGED_MODE) return hr_fail(hr, "CoInitializeEx (thread is already in MTA mode)");
  if (FAILED(hr)) return hr_fail(hr, "CoInitializeEx");

  // S_OK and S_FALSE (already initialized on this thread) both have to be balanced with CoUninitialize.
  dialogs->com_initialized = true;

  return dialogs;
}

Result<std::optional<std::filesystem::path>> Win32FileDialogs::pick_folder(const FileDialogOptions& options) {
  ComPtr<IFileOpenDialog> dialog;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
  if (FAILED(hr)) return hr_fail(hr, "CoCreateInstance(FileOpenDialog)");

  MOLE_TRY(configure(dialog.Get(), options, {}, FOS_PICKFOLDERS));
  MOLE_TRY_ASSIGN(std::optional<std::filesystem::path> path, show_and_get_path(dialog.Get(), static_cast<HWND>(owner_window)));
  return path;
}

Result<std::optional<std::filesystem::path>> Win32FileDialogs::open_file(const FileDialogOptions& options) {
  ComPtr<IFileOpenDialog> dialog;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
  if (FAILED(hr)) return hr_fail(hr, "CoCreateInstance(FileOpenDialog)");

  FilterSpecs filters = build_filter_specs(options.filters);
  MOLE_TRY(configure(dialog.Get(), options, filters.specs, FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
  MOLE_TRY_ASSIGN(std::optional<std::filesystem::path> path, show_and_get_path(dialog.Get(), static_cast<HWND>(owner_window)));
  return path;
}

Result<std::optional<std::filesystem::path>> Win32FileDialogs::save_file(const FileDialogOptions& options) {
  ComPtr<IFileSaveDialog> dialog;
  HRESULT hr = CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
  if (FAILED(hr)) return hr_fail(hr, "CoCreateInstance(FileSaveDialog)");

  FilterSpecs filters = build_filter_specs(options.filters);
  MOLE_TRY(configure(dialog.Get(), options, filters.specs, FOS_OVERWRITEPROMPT));

  if (!options.default_name.empty()) {
    std::wstring default_name = utf8_to_utf16(options.default_name);
    hr = dialog->SetFileName(default_name.c_str());
    if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetFileName");
  }

  if (!options.filters.empty() && !options.filters.front().extensions.empty()) {
    std::wstring default_extension = utf8_to_utf16(options.filters.front().extensions.front());
    hr = dialog->SetDefaultExtension(default_extension.c_str());
    if (FAILED(hr)) return hr_fail(hr, "IFileDialog::SetDefaultExtension");
  }

  MOLE_TRY_ASSIGN(std::optional<std::filesystem::path> path, show_and_get_path(dialog.Get(), static_cast<HWND>(owner_window)));
  return path;
}

} // mole
