#include "editor/actions/node_actions.hpp"

#include <array>
#include <span>

#include "editor/actions/action.hpp"
#include "editor/states/workspace/iscene_modals.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool is_target_valid(const ActionContext& context) {
  return context.scene_context && context.scene_context->scene->is_node_valid(context.node);
}

/** @brief NodeID::INVALID is a valid target here: it means the scene root. */
bool can_add_node(const ActionContext& context) {
  // scene_modals is only absent in contexts built without modals
  return context.scene_context && context.scene_context->scene_modals && (!context.node.is_valid() || context.scene_context->scene->is_node_valid(context.node));
}

bool can_rename_node(const ActionContext& context) {
  return context.scene_context && context.scene_context->scene_modals 
  && context.scene_context->scene->is_node_valid(context.node)
  && context.scene_context->scene->get_manager<NameManager>();
}

Result<void> add_node(const ActionContext& context) {
  context.scene_context->scene_modals->request_add_node(context.node);
  return mole::ok();
}

Result<void> delete_node(const ActionContext& context) {
  MOLE_TRY(context.scene_context->node_operations->destroy(context.node));
  return mole::ok();
}

Result<void> rename_node(const ActionContext& context) {
  context.scene_context->scene_modals->request_node_rename(context.node);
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
  },
  Action{
    .id = NODE_RENAME,
    .label = "Rename...",
    .enabled = &can_rename_node,
    .run = &rename_node
  }
};

} // anonymous

std::span<const Action> get_node_actions() {
  return NODE_ACTIONS;
}

} // mole
