#pragma once

#include <string>
#include <functional>

#include "utils/result.hpp"

namespace mole {

/**
 * @brief Workspace modals that actions can request; the request is shown from the next frame on, and the modal
 * commits its edit itself when confirmed. Requests are made between frames (from actions). Implementations store only
 * plain targets (paths, IDs), never scene pointers, because the modals outlive scene sessions.
 */
class IWorkspaceModals {
public:
  virtual ~IWorkspaceModals() = default;

  /** @brief Requests the rename modal for a file or folder relative to project://assets/; replaces an earlier pending request. */
  virtual void request_rename_asset(std::string path) = 0;
  /** @brief Requests confirmation of something */
  virtual void request_confirmation(std::string what, std::function<Result<void>()> on_confirm) = 0;
};

} // mole
