#pragma once

#include "editor/ieditor_panel.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "editor/context_menus.hpp"
#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
class CommandHistory;
class ProjectAssets;
struct ActionContext;
struct AssetRef;
struct AssetTree;
struct EditorContext;

/**
 * @brief Shows the project's source files as a folder tree with their cooked assets. Cooked assets can be dragged into
 * asset fields, and files and folders have a context menu of asset actions. Rename first opens a modal dialog for the
 * new name and queues its action from there; rename and delete are recorded in the asset undo history.
 */
class AssetBrowserPanel : public IEditorPanel {
public:
  explicit AssetBrowserPanel(const EditorContext& context, ProjectAssets* project_assets, CommandHistory* asset_history);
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

  /** @brief ActionContext with asset_path as the target, for the asset menu. */
  [[nodiscard]] ActionContext make_action_context(std::string_view asset_path) const;
  /** @brief Opens the asset menu for asset_path on right-click. Must follow the row's item directly. */
  Result<void> render_context_menu(std::string_view asset_path);

  /**
   * @brief Opens the rename dialog if the asset menu asked for it, then draws it for dialog_target; queues ASSET_RENAME
   * with the entered name. Must be called at window level.
   */
  Result<void> render_rename_dialog();

  /** @brief File or folder the rename dialog acts on, relative to project://assets/. */
  std::string dialog_target;
  /**
   * @brief Dialog the asset menu asked for this frame, opened by render_rename_dialog: a popup opened from inside the
   * context menu would get the menu's ID stack and never match the window-level BeginPopupModal.
   */
  EAssetMenuRequest requested_dialog = EAssetMenuRequest::NONE;
  /** @brief Edit buffer of the rename dialog, NUL-terminated. */
  std::array<char, 256> rename_buffer{};

  ProjectAssets* project_assets;
  CommandHistory* asset_history;

  const EditorContext* editor_context;
  ActionRegistry* action_registry;
};

} // mole
