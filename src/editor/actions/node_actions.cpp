#include "editor/actions/node_actions.hpp"

#include <array>
#include <span>

#include "editor/actions/action.hpp"
#include "editor/states/workspace/iscene_dialogs.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool is_target_valid(const ActionContext& context) {
  return context.scene_context && context.scene_context->scene->is_node_valid(context.node);
}

/** @brief NodeID::INVALID is a valid target here: it means the scene root. */
bool can_add_node(const ActionContext& context) {
  // scene_dialogs is only absent in contexts built without dialogs
  return context.scene_context && context.scene_context->scene_dialogs && (!context.node.is_valid() || context.scene_context->scene->is_node_valid(context.node));
}

Result<void> add_node(const ActionContext& context) {
  context.scene_context->scene_dialogs->request_add_node(context.node);
  return mole::ok();
}

Result<void> delete_node(const ActionContext& context) {
  MOLE_TRY(context.scene_context->node_operations->destroy(context.node));
  return mole::ok();
}

constexpr std::array NODE_ACTIONS{
  Action{
    .id = NODE_ADD,
    .label = "Add Node...",
    .enabled = &can_add_node,
    .run = &add_node
  },
  Action{
    .id = NODE_DELETE,
    .label = "Delete",
    .enabled = &is_target_valid,
    .run = &delete_node
  }
};

} // anonymous

std::span<const Action> get_node_actions() {
  return NODE_ACTIONS;
}

} // mole
