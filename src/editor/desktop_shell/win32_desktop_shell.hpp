#pragma once

#include "editor/idesktop_shell.hpp"

#include <filesystem>
#include <memory>

#include "utils/result.hpp"

namespace mole {

/**
 * @brief IDesktopShell on top of ShellExecuteExW and SHOpenFolderAndSelectItems. Initializes COM in single-threaded
 * mode for the creating thread and uninitializes it on destruction.
 */
class Win32DesktopShell : public IDesktopShell {
public:
  ~Win32DesktopShell() override;

  Result<void> open_path(const std::filesystem::path& path) override;
  Result<void> reveal_path(const std::filesystem::path& path) override;

  /** @param owner_window HWND used as parent for shell UI. */
  static Result<std::unique_ptr<Win32DesktopShell>> create(void* owner_window);
private:
  explicit Win32DesktopShell(void* owner_window);

  bool com_initialized = false;
  void* owner_window; // HWND, owned by the window
};

} // mole
