#include "editor/actions/asset_actions.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include "editor/actions/action.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/delete_asset_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/idesktop_shell.hpp"
#include "editor/states/workspace/iworkspace_dialogs.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/states/workspace/iscene_switcher.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool is_target_path_valid(const ActionContext& context) {
  return !context.asset_path.empty();
}

/** @brief An undoable file operation also needs the asset history to record it in. */
bool is_undoable_target_valid(const ActionContext& context) {
  return context.asset_history && is_target_path_valid(context);
}

/** @brief Rename asks for the new name in a dialog first, which then records the rename itself. */
bool can_request_rename(const ActionContext& context) {
  return context.workspace_dialogs && is_target_path_valid(context);
}

bool can_open_scene(const ActionContext& context) {
  return context.scene_switcher 
  && is_target_path_valid(context) 
  && context.asset.type == EAssetType::Scene; 
}

Result<void> open_asset_file(const ActionContext& context) {
  MOLE_TRY_ASSIGN(std::filesystem::path path, context.project_assets->get_real_path(context.asset_path), "asset {}", context.asset_path);
  MOLE_TRY(context.editor_context.desktop_shell->open_path(path));
  return mole::ok();
}

Result<void> rename_asset_file(const ActionContext& context) {
  context.workspace_dialogs->request_rename_asset(std::string(context.asset_path));
  return mole::ok();
}

Result<void> delete_asset_file(const ActionContext& context) {
  MOLE_TRY(context.asset_history->push(std::make_unique<DeleteAssetCommand>(context.project_assets, std::string(context.asset_path))), "deleting {}", context.asset_path);
  return mole::ok();
}

Result<void> open_scene_asset(const ActionContext& context) {
  context.scene_switcher->request_scene_load(std::string(context.asset_path));
  return mole::ok();
}

constexpr std::array ASSET_ACTIONS{
  Action{
    .id = ASSET_FILE_OPEN,
    .label = "Open file",
    .enabled = &is_target_path_valid,
    .run = &open_asset_file
  },
  Action{
    .id = ASSET_FILE_RENAME,
    .label = "Rename...",
    .enabled = &can_request_rename,
    .run = &rename_asset_file
  },
  Action{
    .id = ASSET_FILE_DELETE,
    .label = "Delete",
    .enabled = &is_undoable_target_valid,
    .run = &delete_asset_file
  },
  Action{
    .id = ASSET_SCENE_OPEN,
    .label = "Open in viewport",
    .enabled = &can_open_scene,
    .run = &open_scene_asset
  }
};

} // anonymous

std::span<const Action> get_asset_actions() {
  return ASSET_ACTIONS;
}

} // mole
