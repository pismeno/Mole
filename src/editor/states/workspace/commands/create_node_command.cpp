#include "editor/states/workspace/commands/create_node_command.hpp"

#include <string>
#include <utility>

#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

CreateNodeCommand::CreateNodeCommand(Scene* scene, UUID node_uuid, UUID parent_uuid, std::string node_type) :
  node_uuid(node_uuid),
  parent_uuid(parent_uuid),
  node_type(std::move(node_type)),
  scene(scene) {}

Result<void> CreateNodeCommand::execute() {
  NodeID parent_id = NodeID::INVALID;
  if (!parent_uuid.is_nil()) {
    parent_id = scene->get_node_by_uuid(parent_uuid);
    if (!parent_id.is_valid()) return mole::fail("Parent node " + parent_uuid.to_string() + " no longer exists");
  }

  NodeID created = scene->create_node(parent_id, node_type, node_uuid);
  if (!created.is_valid()) return mole::fail("Failed to create node " + node_uuid.to_string() + " of type " + node_type + " (UUID already in use or node limit reached)");
  return mole::ok();
}

Result<void> CreateNodeCommand::undo() {
  NodeID node_id = scene->get_node_by_uuid(node_uuid);
  if (!node_id.is_valid()) return mole::fail("Node " + node_uuid.to_string() + " no longer exists");

  // Never destroy a subtree this command didn't create; with a consistent history, later child creations are undone first
  if (!scene->get_nodes_children(node_id).empty()) return mole::fail("Node " + node_uuid.to_string() + " has children, undo history out of sync");

  scene->destroy_node(node_id);
  return mole::ok();
}

} // mole
