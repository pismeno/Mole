#include "editor/states/workspace/commands/rename_node_command.hpp"

#include <string>
#include <utility>

#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

RenameNodeCommand::RenameNodeCommand(Scene* scene, UUID node_uuid, std::string old_name, std::string new_name) :
  node_uuid(node_uuid),
  old_name(std::move(old_name)),
  new_name(std::move(new_name)),
  scene(scene) {}

Result<void> RenameNodeCommand::execute() {
  MOLE_TRY(apply(new_name));
  return mole::ok();
}

Result<void> RenameNodeCommand::undo() {
  MOLE_TRY(apply(old_name));
  return mole::ok();
}

Result<void> RenameNodeCommand::apply(const std::string& name) {
  NodeID node_id = scene->get_node_by_uuid(node_uuid);
  if (!node_id.is_valid()) return mole::fail("Node " + node_uuid.to_string() + " no longer exists");

  MOLE_TRY_ASSIGN(NameManager& name_manager, scene->get_manager<NameManager>(), "node {}", node_uuid.to_string());
  MOLE_TRY(name_manager.set_name(node_id, name), "node {}", node_uuid.to_string());
  return mole::ok();
}

} // mole
