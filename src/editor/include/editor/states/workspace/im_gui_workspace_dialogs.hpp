#pragma once

#include "editor/states/workspace/iworkspace_dialogs.hpp"

#include <array>
#include <functional>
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
  void request_confirmation(std::string what, std::function<Result<void>()> on_confirm) override;

  /**
   * @brief Opens the requested dialog, then draws the open one. Call once per frame at window level, after all panels:
   * a confirmed dialog commits its edit right away.
   */
  Result<void> render();
private:
  Result<void> render_rename_modal();
  Result<void> render_confirmation_modal();
  /** @brief Pushes the rename of target (relative to project://assets/) to new_name onto the asset history. */
  Result<void> push_rename(const std::string& target, const std::string& new_name);

  /** @brief Rename target requested since the last render(), opened by it. */
  std::optional<std::string> requested_rename;
  /** @brief File or folder the rename dialog acts on, relative to project://assets/. */
  std::string rename_target;
  /** @brief Whole extension of rename_target (".scene.json"); empty for folders and files without one. */
  std::string rename_extension;
  /** @brief Folders are renamed as one name, without the extension field. */
  bool rename_target_is_folder = false;
  /** @brief Edit buffer of the name without its extension, NUL-terminated. */
  std::array<char, 256> rename_buffer{};
  /** @brief Edit buffer of the extension field, NUL-terminated. */
  std::array<char, 256> rename_extension_buffer{};

  struct Confirmation{
    std::string what;
    std::function<Result<void>()> on_confirm;
  };
  std::optional<Confirmation> requested_confirmation;
  Confirmation confirmation;

  ProjectAssets* project_assets;
  CommandHistory* asset_history;
};

} // mole
