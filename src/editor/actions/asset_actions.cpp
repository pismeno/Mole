#include "editor/actions/asset_actions.hpp"

#include <array>
#include <filesystem>
#include <span>

#include "editor/actions/action.hpp"
#include "editor/editor_context.hpp"
#include "editor/idesktop_shell.hpp"
#include "editor/project_assets.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool is_target_valid(const ActionContext& context) {
  return !context.asset_path.empty();
}

Result<void> open_asset(const ActionContext& context) {
  MOLE_TRY_ASSIGN(std::filesystem::path path, context.project_assets->get_real_path(context.asset_path), "asset {}", context.asset_path);
  MOLE_TRY(context.editor_context.desktop_shell->open_path(path));
  return mole::ok();
}

constexpr std::array ASSET_ACTIONS{
  Action{
    .id = ASSET_OPEN,
    .label = "Open with default app",
    .enabled = &is_target_valid,
    .run = &open_asset
  }
};

} // anonymous

std::span<const Action> get_asset_actions() {
  return ASSET_ACTIONS;
}

} // mole
