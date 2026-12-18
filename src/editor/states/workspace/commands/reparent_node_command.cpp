#include "editor/states/workspace/commands/reparent_node_command.hpp"

#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

ReparentNodeCommand::ReparentNodeCommand(Scene* scene, UUID node_uuid, UUID old_parent_uuid, UUID new_parent_uuid) :
  node_uuid(node_uuid),
  old_parent_uuid(old_parent_uuid),
  new_parent_uuid(new_parent_uuid),
  scene(scene) {}

Result<void> ReparentNodeCommand::execute() {
  MOLE_TRY(apply(new_parent_uuid));
  return mole::ok();
}

Result<void> ReparentNodeCommand::undo() {
  MOLE_TRY(apply(old_parent_uuid));
  return mole::ok();
}

Result<void> ReparentNodeCommand::apply(UUID parent_uuid) {
  NodeID node_id = scene->get_node_by_uuid(node_uuid);
  if (!node_id.is_valid()) return mole::fail("Node " + node_uuid.to_string() + " no longer exists");

  NodeID parent_id = NodeID::INVALID;
  if (!parent_uuid.is_nil()) {
    parent_id = scene->get_node_by_uuid(parent_uuid);
    if (!parent_id.is_valid()) return mole::fail("Parent node " + parent_uuid.to_string() + " no longer exists");
  }

  MOLE_TRY(scene->reparent_node(node_id, parent_id), "node {}", node_uuid.to_string());
  return mole::ok();
}

} // mole
