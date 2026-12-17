#include "editor/states/workspace/context_menus.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/asset_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

/** @brief A menu item for one action: labelled by the action, greyed out while it is disabled, queued on click. */
Result<void> render_action_menu_item(ActionRegistry& action_registry, std::string_view action_id, const ActionContext& action_context) {
  MOLE_TRY_ASSIGN(const Action& action, action_registry.find(action_id));
  if (ImGui::MenuItem(std::string(action.label).c_str(), nullptr, false, action.enabled(action_context))) {
    MOLE_TRY(action_registry.queue_action(action_id, action_context));
  }
  return mole::ok();
}

} // anonymous

Result<void> render_node_menu(ActionRegistry& action_registry, const ActionContext& action_context) {
  const SceneContext& scene_context = *action_context.scene_context;
  const NodeID target = action_context.node;

  if (ImGuiMenuScope menu{target.is_valid() ? "Add Child" : "Add Node"}) {
    for (std::string_view type : scene_context.scene->get_node_types()) {
      if (ImGui::MenuItem(std::string(type).c_str())) {
        MOLE_TRY(scene_context.node_operations->create_child(target, type));
      }
    }
  }

  if (target.is_valid()) {
    ImGui::Separator();
    MOLE_TRY(render_action_menu_item(action_registry, NODE_DELETE, action_context));
  }

  return mole::ok();
}

Result<void> render_asset_menu(ActionRegistry& action_registry, const ActionContext& action_context) {
  switch (action_context.asset.type) {
    case EAssetType::Scene:
      MOLE_TRY(render_action_menu_item(action_registry, ASSET_SCENE_OPEN, action_context));
    case EAssetType::Unkown:
      break;
    default:
      break;
  }

  if (!action_context.asset_path.empty()) {
    MOLE_TRY(render_action_menu_item(action_registry, ASSET_FILE_OPEN, action_context));
    ImGui::Separator();
  
    MOLE_TRY(render_action_menu_item(action_registry, ASSET_FILE_RENAME, action_context));
    MOLE_TRY(render_action_menu_item(action_registry, ASSET_FILE_DELETE, action_context));
  }
  
  return mole::ok();
}

} // mole
