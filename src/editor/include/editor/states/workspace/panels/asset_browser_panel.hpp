#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include <cstdint>
#include <string_view>

#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
class CommandHistory;
class ISceneSwitcher;
class IWorkspaceDialogs;
class ProjectAssets;
struct ActionContext;
struct AssetRef;
struct AssetTree;
struct EditorContext;

/**
 * @brief Shows the project's source files as a folder tree with their cooked assets. Cooked assets can be dragged into
 * asset fields, and files and folders have a context menu of asset actions. Rename requests the rename dialog, which
 * asks for the new name; rename and delete are recorded in the asset undo history.
 */
class AssetBrowserPanel : public IEditorPanel {
public:
  explicit AssetBrowserPanel(const EditorContext& context, ProjectAssets* project_assets, CommandHistory* asset_history, IWorkspaceDialogs* workspace_dialogs, ISceneSwitcher* scene_switcher);
  ~AssetBrowserPanel() override;

  Result<void> render(uint32_t dockspace_id) override;

private:
  /** @brief Draws a non-root folder as a tree node. Names repeat across folders, so the unique path goes into the ID. */
  Result<void> draw_folder(const AssetTree& tree, uint32_t folder_index);
  /** @brief Draws a folder's subfolders as tree nodes, followed by one row per source file. */
  Result<void> draw_folder_contents(const AssetTree& tree, uint32_t folder_index);
  /**
   * @brief Draws one source file. A single cooked asset is merged into the file row, several become child rows of an
   * expandable node, and none gives a dimmed row whose status says why.
   */
  Result<void> draw_file_row(const AssetTree& tree, uint32_t file);
  /** @brief Draws one cooked asset of a file that has several, as a draggable leaf row. */
  Result<void> draw_cooked_asset_row(const AssetTree& tree, uint32_t file, const AssetRef& asset);

  /**
   * @brief ActionContext with asset_path and asset as the targets, for the asset menu. asset is the cooked asset the row
   * stands for, AssetRef{} for folders and for files without exactly one cooked asset.
   */
  [[nodiscard]] ActionContext make_action_context(std::string_view asset_path, const AssetRef& asset) const;
  /** @brief Opens the asset menu for asset_path and asset (see make_action_context) on right-click. Must follow the row's item directly. */
  Result<void> render_context_menu(std::string_view asset_path, const AssetRef& asset);

  ProjectAssets* project_assets;
  CommandHistory* asset_history;
  IWorkspaceDialogs* workspace_dialogs;
  ISceneSwitcher* scene_switcher;

  const EditorContext* editor_context;
  ActionRegistry* action_registry;
};

} // mole
