#pragma once

#include <string>
#include <functional>

#include "utils/result.hpp"

namespace mole {

/**
 * @brief Modal workspace dialogs that actions can request; the request is shown from the next frame on, and the dialog
 * commits its edit itself when confirmed. Requests are made between frames (from actions). Implementations store only
 * plain targets (paths, IDs), never scene pointers, because the dialogs outlive scene sessions.
 */
class IWorkspaceDialogs {
public:
  virtual ~IWorkspaceDialogs() = default;

  /** @brief Requests the rename dialog for a file or folder relative to project://assets/; replaces an earlier pending request. */
  virtual void request_rename_asset(std::string path) = 0;
  /** @brief Requests confirmation of something */
  virtual void request_confirmation(std::string what, std::function<Result<void>()> on_confirm) = 0;
};

} // mole
