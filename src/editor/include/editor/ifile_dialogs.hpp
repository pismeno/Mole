#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "utils/result.hpp"

namespace mole {

class IWindow;

struct FileDialogFilter {
  /** @brief Display name, e.g. "Scenes". */
  std::string name;
  /** @brief Extensions without "*." or the leading dot, e.g. {"scene.json"}. Empty matches every file. */
  std::vector<std::string> extensions;
};

struct FileDialogOptions {
  std::string title;
  /** @brief Folder the dialog starts in. Ignored if it's empty or not an existing directory. */
  std::filesystem::path default_location;
  /** @brief Ignored by pick_folder. */
  std::vector<FileDialogFilter> filters;
  /** @brief Only used by save_file. */
  std::string default_name;
};

/**
 * @brief Native modal file dialogs. Every call blocks until the user confirms or cancels and must be made on the main
 * thread, outside an ImGui frame. A cancelled dialog returns std::nullopt.
 */
class IFileDialogs {
public:
  virtual ~IFileDialogs() = default;

  /** @brief Lets the user pick an existing folder. */
  [[nodiscard]] virtual Result<std::optional<std::filesystem::path>> pick_folder(const FileDialogOptions& options) = 0;

  /** @brief Lets the user pick an existing file. */
  [[nodiscard]] virtual Result<std::optional<std::filesystem::path>> open_file(const FileDialogOptions& options) = 0;

  /**
   * @brief Lets the user pick a file path to save to. Asks before overwriting. If the typed name has no extension, the
   * first extension of the first filter is appended.
   */
  [[nodiscard]] virtual Result<std::optional<std::filesystem::path>> save_file(const FileDialogOptions& options) = 0;

  /**
   * @brief Factory method to create the platform implementation.
   * @param owner Window the dialogs are modal to. Only its native handle is kept.
   */
  static Result<std::unique_ptr<IFileDialogs>> create(const IWindow& owner);
};

} // mole
