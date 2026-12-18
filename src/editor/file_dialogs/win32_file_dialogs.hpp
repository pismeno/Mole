#pragma once

#include "editor/ifile_dialogs.hpp"

#include <filesystem>
#include <memory>
#include <optional>

#include "utils/result.hpp"

namespace mole {

/**
 * @brief IFileDialogs on top of the Windows shell dialogs (IFileOpenDialog / IFileSaveDialog). Initializes COM in
 * single-threaded mode for the creating thread and uninitializes it on destruction.
 */
class Win32FileDialogs : public IFileDialogs {
public:
  ~Win32FileDialogs() override;

  Result<std::optional<std::filesystem::path>> pick_folder(const FileDialogOptions& options) override;
  Result<std::optional<std::filesystem::path>> open_file(const FileDialogOptions& options) override;
  Result<std::optional<std::filesystem::path>> save_file(const FileDialogOptions& options) override;

  /** @param owner_window HWND of the window the dialogs are modal to. */
  static Result<std::unique_ptr<Win32FileDialogs>> create(void* owner_window);
private:
  explicit Win32FileDialogs(void* owner_window);

  bool com_initialized = false;
  void* owner_window; // HWND, owned by the window
};

} // mole
