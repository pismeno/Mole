#pragma once

#include <filesystem>
#include <memory>

#include "utils/result.hpp"

namespace mole {

class IWindow;

/**
 * @brief Hands files and folders to the OS desktop shell. Calls must be made on the main thread, from update(), never
 * inside an ImGui frame (the shell may show modal UI). Paths are real filesystem paths; resolve virtual paths with
 * IFileSystem::resolve() first.
 */
class IDesktopShell {
public:
  virtual ~IDesktopShell() = default;

  /** @brief Opens the file or folder with its default handler. Cancelling the "Open with" picker is not a failure. */
  [[nodiscard]] virtual Result<void> open_path(const std::filesystem::path& path) = 0;

  /** @brief Opens the containing folder in the system file browser with the item selected. */
  [[nodiscard]] virtual Result<void> reveal_path(const std::filesystem::path& path) = 0;

  /**
   * @brief Factory method to create the platform implementation.
   * @param owner Window used as parent for shell UI. Only its native handle is kept.
   */
  static Result<std::unique_ptr<IDesktopShell>> create(const IWindow& owner);
};

} // mole
