#include "editor/states/workspace/context_menus.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/asset_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "node_system/node_types.hpp"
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
  MOLE_TRY(render_action_menu_item(action_registry, NODE_ADD, action_context));
  if (action_context.node.is_valid()) {
    MOLE_TRY(render_action_menu_item(action_registry, NODE_RENAME, action_context));
    ImGui::Separator();
    MOLE_TRY(render_action_menu_item(action_registry, NODE_DELETE, action_context));
  }

  return mole::ok();
}

Result<void> render_asset_menu(ActionRegistry& action_registry, const ActionContext& action_context) {
  switch (action_context.asset.type) {
    case EAssetType::Scene:
      MOLE_TRY(render_action_menu_item(action_registry, ASSET_SCENE_OPEN, action_context));
      break;
    case EAssetType::Material:
      MOLE_TRY(render_action_menu_item(action_registry, ASSET_MATERIAL_OPEN, action_context));
      break;
    case EAssetType::Text:
    case EAssetType::GenericBinary:
    case EAssetType::VertexShader:
    case EAssetType::FragmentShader:
    case EAssetType::ComputeShader:
    case EAssetType::GeometryShader:
    case EAssetType::TessControlShader:
    case EAssetType::TessEvaluationShader:
    case EAssetType::Image:
    case EAssetType::Unkown:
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
