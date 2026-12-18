#include "editor/states/workspace/commands/destroy_node_command.hpp"

#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/states/workspace/commands/edit_node_manager_command.hpp"
#include "node_system/inode_manager.hpp"
#include "node_system/manager_reflector_binder.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

DestroyNodeCommand::DestroyNodeCommand(Scene* scene, ReadBinder* read_binder, WriteBinder* write_binder, UUID node_uuid) :
  node_uuid(node_uuid),
  scene(scene),
  read_binder(read_binder),
  write_binder(write_binder) {}

Result<void> DestroyNodeCommand::execute() {
  NodeID node_id = scene->get_node_by_uuid(node_uuid);
  if (!node_id.is_valid()) return mole::fail("Node " + node_uuid.to_string() + " no longer exists");

  // Snapshot on every execute (also redo), so the snapshot always matches the state being destroyed
  snapshots.clear();
  MOLE_TRY(snapshot_subtree(node_id), "node {}", node_uuid.to_string());

  scene->destroy_node(node_id);
  return mole::ok();
}

Result<void> DestroyNodeCommand::undo() {
  // Create every node first, so manager data referring to other nodes of the subtree can resolve them
  for (const NodeSnapshot& snapshot : snapshots) {
    NodeID parent_id = NodeID::INVALID;
    if (!snapshot.parent_uuid.is_nil()) {
      parent_id = scene->get_node_by_uuid(snapshot.parent_uuid);
      if (!parent_id.is_valid()) return mole::fail("Parent " + snapshot.parent_uuid.to_string() + " of node " + snapshot.uuid.to_string() + " no longer exists");
    }

    NodeID restored = scene->create_node(parent_id, snapshot.type, snapshot.uuid);
    if (!restored.is_valid()) return mole::fail("Failed to recreate node " + snapshot.uuid.to_string() + " (UUID already in use or node limit reached)");
  }

  for (const NodeSnapshot& snapshot : snapshots) {
    for (const auto& [type_id, data] : snapshot.managers.items()) {
      MOLE_TRY(EditNodeManagerCommand::apply(*scene, *read_binder, snapshot.uuid, type_id, data), "restoring node {}", snapshot.uuid.to_string());
    }
  }

  return mole::ok();
}

Result<void> DestroyNodeCommand::snapshot_subtree(NodeID root_id) {
  std::vector<NodeID> stack = {root_id};
  while (!stack.empty()) {
    NodeID node_id = stack.back();
    stack.pop_back();

    NodeSnapshot snapshot{
      .type = std::string(scene->get_node_type(node_id)),
      .managers = nlohmann::json::object()
    };
    MOLE_TRY_ASSIGN(snapshot.uuid, scene->get_uuid(node_id));

    const NodeID parent_id = scene->get_nodes_parent(node_id);
    if (parent_id.is_valid()) {
      MOLE_TRY_ASSIGN(snapshot.parent_uuid, scene->get_uuid(parent_id), "parent of node {}", snapshot.uuid.to_string());
    }

    for (INodeManager* manager : scene->get_node_managers(node_id)) {
      const WriteBinder::Entry* entry = write_binder->get_entry(manager->get_name());
      if (!entry) continue; // managers without a reflector binding have no serializable data

      nlohmann::json data;
      JsonWriteReflector writer(data);
      entry->reflect(manager, node_id, writer, *scene);
      snapshot.managers[entry->type_id] = std::move(data);
    }

    snapshots.push_back(std::move(snapshot));

    // Push children reversed so they pop, and are restored, in their original order
    std::vector<NodeID> children = scene->get_nodes_children(node_id);
    stack.insert(stack.end(), children.rbegin(), children.rend());
  }

  return mole::ok();
}

} // mole
