#include "editor/actions/asset_actions.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include "editor/actions/action.hpp"
#include "editor/command_history.hpp"
#include "editor/commands/delete_asset_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/idesktop_shell.hpp"
#include "editor/iworkspace_dialogs.hpp"
#include "editor/project_assets.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool is_target_valid(const ActionContext& context) {
  return !context.asset_path.empty();
}

/** @brief An undoable file operation also needs the asset history to record it in. */
bool is_undoable_target_valid(const ActionContext& context) {
  return context.asset_history && is_target_valid(context);
}

/** @brief Rename asks for the new name in a dialog first, which then records the rename itself. */
bool can_request_rename(const ActionContext& context) {
  return context.workspace_dialogs && is_target_valid(context);
}

Result<void> open_asset(const ActionContext& context) {
  MOLE_TRY_ASSIGN(std::filesystem::path path, context.project_assets->get_real_path(context.asset_path), "asset {}", context.asset_path);
  MOLE_TRY(context.editor_context.desktop_shell->open_path(path));
  return mole::ok();
}

Result<void> rename_asset(const ActionContext& context) {
  context.workspace_dialogs->request_rename_asset(std::string(context.asset_path));
  return mole::ok();
}

Result<void> delete_asset(const ActionContext& context) {
  MOLE_TRY(context.asset_history->push(std::make_unique<DeleteAssetCommand>(context.project_assets, std::string(context.asset_path))), "deleting {}", context.asset_path);
  return mole::ok();
}

constexpr std::array ASSET_ACTIONS{
  Action{
    .id = ASSET_OPEN,
    .label = "Open with default app",
    .enabled = &is_target_valid,
    .run = &open_asset
  },
  Action{
    .id = ASSET_RENAME,
    .label = "Rename...",
    .enabled = &can_request_rename,
    .run = &rename_asset
  },
  Action{
    .id = ASSET_DELETE,
    .label = "Delete",
    .enabled = &is_undoable_target_valid,
    .run = &delete_asset
  }
};

} // anonymous

std::span<const Action> get_asset_actions() {
  return ASSET_ACTIONS;
}

} // mole
