#include "editor/states/workspace/node_operations.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/create_node_command.hpp"
#include "editor/states/workspace/commands/destroy_node_command.hpp"
#include "editor/states/workspace/commands/edit_node_manager_command.hpp"
#include "editor/states/workspace/commands/reparent_node_command.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

NodeOperations::NodeOperations(const SceneContext& scene_context) :
  scene(scene_context.scene),
  selection(scene_context.selection),
  read_binder(scene_context.read_binder),
  write_binder(scene_context.write_binder),
  command_history(scene_context.command_history) {}

Result<NodeID> NodeOperations::create_child(NodeID parent_id, std::string_view node_type) {
  UUID parent_uuid{}; // nil = scene root
  if (parent_id.is_valid()) {
    if (!scene->is_node_valid(parent_id)) return mole::fail("Parent node no longer exists");
    MOLE_TRY_ASSIGN(parent_uuid, scene->get_uuid(parent_id), "parent of new {} node", node_type);
  }

  const UUID node_uuid = UUID::generate_v4();
  MOLE_TRY(command_history->push(std::make_unique<CreateNodeCommand>(scene, node_uuid, parent_uuid, std::string(node_type))), "add {} node", node_type);

  NodeID created = scene->get_node_by_uuid(node_uuid);
  selection->select(created);
  return created;
}

Result<void> NodeOperations::destroy(NodeID node_id) {
  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(node_id));
  MOLE_TRY(command_history->push(std::make_unique<DestroyNodeCommand>(scene, read_binder, write_binder, node_uuid)), "node {}", node_uuid.to_string());

  // The selection may have been the node or one of its descendants; later panels this frame must not see it
  if (!scene->is_node_valid(selection->get_selected())) selection->clear();
  return mole::ok();
}

bool NodeOperations::can_reparent(NodeID node_id, NodeID new_parent_id) const {
  if (!scene->is_node_valid(node_id) || node_id == new_parent_id) return false;
  if (scene->get_nodes_parent(node_id) == new_parent_id) return false;
  if (new_parent_id == NodeID::INVALID) return true;
  return scene->is_node_valid(new_parent_id) && !scene->is_ancestor_of(node_id, new_parent_id);
}

Result<void> NodeOperations::reparent(NodeID node_id, NodeID new_parent_id) {
  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(node_id));
  const NodeID old_parent_id = scene->get_nodes_parent(node_id);

  UUID old_parent_uuid{}; // nil = scene root
  if (old_parent_id.is_valid()) {
    MOLE_TRY_ASSIGN(old_parent_uuid, scene->get_uuid(old_parent_id), "old parent of node {}", node_uuid.to_string());
  }
  UUID new_parent_uuid{};
  if (new_parent_id.is_valid()) {
    MOLE_TRY_ASSIGN(new_parent_uuid, scene->get_uuid(new_parent_id), "new parent of node {}", node_uuid.to_string());
  }

  MOLE_TRY(command_history->push(std::make_unique<ReparentNodeCommand>(scene, node_uuid, old_parent_uuid, new_parent_uuid)), "node {}", node_uuid.to_string());
  return mole::ok();
}

Result<void> NodeOperations::rename(NodeID node_id, std::string new_name) {
  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(node_id));
  MOLE_TRY_ASSIGN(const NameManager& name_manager, scene->get_manager<NameManager>(), "node {}", node_uuid.to_string());
  MOLE_TRY_ASSIGN(std::string_view old_name, name_manager.get_name(node_id), "node {}", node_uuid.to_string());
  // An unchanged name would only add an undo step that does nothing
  if (old_name == new_name) return mole::ok();

  // Same layout NameManager::reflect reads, applied through the read binder like an inspector edit
  nlohmann::json before = {
    {"name", std::string(old_name)}
  };
  nlohmann::json after = {
    {"name", std::move(new_name)}
  };
  MOLE_TRY(command_history->push(std::make_unique<EditNodeManagerCommand>(scene, read_binder, node_uuid, NameManager::TYPE_ID, std::move(before), std::move(after))), "renaming node {}", node_uuid.to_string());
  return mole::ok();
}

} // mole
