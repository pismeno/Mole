#include "win32_desktop_shell.hpp"

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <system_error>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include "editor/win32/win32_result.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

struct IdListDeleter {
  void operator()(ITEMIDLIST_ABSOLUTE* ptr) const { ILFree(ptr); }
};

Result<std::filesystem::path> to_existing_absolute(const std::filesystem::path& path) {
  std::error_code ec;
  std::filesystem::path absolute = std::filesystem::absolute(path, ec);
  if (ec) return mole::fail(std::format("Cannot make path absolute: {} ({})", path.string(), ec.message()));

  bool exists = std::filesystem::exists(absolute, ec);
  if (ec || !exists) return mole::fail(std::format("Path does not exist: {}", absolute.string()));

  return absolute;
}

} // anonymous namespace

Win32DesktopShell::Win32DesktopShell(void* owner_window) :
  owner_window(owner_window) {}

Win32DesktopShell::~Win32DesktopShell() {
  if (com_initialized) CoUninitialize();
}

Result<std::unique_ptr<Win32DesktopShell>> Win32DesktopShell::create(void* owner_window) {
  auto shell = std::unique_ptr<Win32DesktopShell>(new Win32DesktopShell(owner_window));

  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (hr == RPC_E_CHANGED_MODE) return hr_fail(hr, "CoInitializeEx (thread is already in MTA mode)");
  if (FAILED(hr)) return hr_fail(hr, "CoInitializeEx");

  // S_OK and S_FALSE (already initialized on this thread) both have to be balanced with CoUninitialize.
  shell->com_initialized = true;

  return shell;
}

Result<void> Win32DesktopShell::open_path(const std::filesystem::path& path) {
  MOLE_TRY_ASSIGN(std::filesystem::path absolute, to_existing_absolute(path));

  std::wstring file = absolute.wstring();
  SHELLEXECUTEINFOW info{
    .cbSize = sizeof(SHELLEXECUTEINFOW),
    .fMask = SEE_MASK_NOASYNC,
    .hwnd = static_cast<HWND>(owner_window),
    .lpVerb = nullptr,
    .lpFile = file.c_str(),
    .nShow = SW_SHOWNORMAL
  };

  if (!ShellExecuteExW(&info)) {
    DWORD error = GetLastError();
    // The user cancelled the "How do you want to open this file?" picker: documented normal path, not a failure.
    if (error == ERROR_CANCELLED) return mole::ok();
    return win32_fail(error, std::format("ShellExecuteExW({})", absolute.string()));
  }

  return mole::ok();
}

Result<void> Win32DesktopShell::reveal_path(const std::filesystem::path& path) {
  MOLE_TRY_ASSIGN(std::filesystem::path absolute, to_existing_absolute(path));

  // ILCreateFromPathW doesn't set the last error reliably, so this failure carries no system code.
  std::unique_ptr<ITEMIDLIST_ABSOLUTE, IdListDeleter> pidl(ILCreateFromPathW(absolute.wstring().c_str()));
  if (!pidl) return mole::fail(std::format("ILCreateFromPathW failed for {}", absolute.string()));

  // cidl = 0: pidl is the item itself, so Explorer opens its parent folder and selects it.
  HRESULT hr = SHOpenFolderAndSelectItems(pidl.get(), 0, nullptr, 0);
  if (FAILED(hr)) return hr_fail(hr, "SHOpenFolderAndSelectItems");

  return mole::ok();
}

} // mole
