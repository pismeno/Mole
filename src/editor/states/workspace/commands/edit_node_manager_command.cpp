#include "editor/states/workspace/commands/edit_node_manager_command.hpp"

#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "node_system/inode_manager.hpp"
#include "node_system/manager_reflector_binder.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

EditNodeManagerCommand::EditNodeManagerCommand(Scene* scene, ReadBinder* read_binder, UUID node_uuid, std::string type_id, nlohmann::json before, nlohmann::json after) :
  node_uuid(node_uuid),
  type_id(std::move(type_id)),
  before(std::move(before)),
  after(std::move(after)),
  scene(scene),
  read_binder(read_binder) {}

Result<void> EditNodeManagerCommand::execute() {
  return apply(*scene, *read_binder, node_uuid, type_id, after);
}

Result<void> EditNodeManagerCommand::undo() {
  return apply(*scene, *read_binder, node_uuid, type_id, before);
}

Result<void> EditNodeManagerCommand::apply(Scene& scene, const ReadBinder& read_binder, UUID node_uuid, std::string_view type_id, const nlohmann::json& data) {
  NodeID node_id = scene.get_node_by_uuid(node_uuid);
  if (!node_id.is_valid()) return mole::fail("Node " + node_uuid.to_string() + " no longer exists");

  const ReadBinder::Entry* entry = read_binder.get_entry(type_id);
  if (!entry) return mole::fail("Manager '" + std::string(type_id) + "' has no reflector binding");

  INodeManager* manager = scene.get_manager_by_name(type_id);
  if (!manager) return mole::fail("Manager '" + std::string(type_id) + "' is not part of the scene");

  JsonReadReflector reader(data);
  entry->reflect(manager, node_id, reader, scene);

  return mole::ok();
}

} // mole
