#pragma once

#include "editor/states/workspace/iworkspace_dialogs.hpp"

#include <array>
#include <optional>
#include <string>

#include "utils/result.hpp"

namespace mole {

class CommandHistory;
class ProjectAssets;

/**
 * @brief ImGui implementation of the workspace dialogs, owned by WorkspaceState. Each dialog is opened by render() in
 * the frame after its request, and its confirm button pushes the edit onto the matching undo history.
 */
class ImGuiWorkspaceDialogs : public IWorkspaceDialogs {
public:
  explicit ImGuiWorkspaceDialogs(ProjectAssets* project_assets, CommandHistory* asset_history);

  void request_rename_asset(std::string path) override;

  /**
   * @brief Opens the requested dialog, then draws the open one. Call once per frame at window level, after all panels:
   * a confirmed dialog commits its edit right away.
   */
  Result<void> render();

private:
  /** @brief Rename target requested since the last render(), opened by it. */
  std::optional<std::string> requested_rename;
  /** @brief File or folder the rename dialog acts on, relative to project://assets/. */
  std::string rename_target;
  /** @brief Edit buffer of the rename dialog, NUL-terminated. */
  std::array<char, 256> rename_buffer{};

  ProjectAssets* project_assets;
  CommandHistory* asset_history;
};

} // mole
