#include "node_system/managers/name_manager.hpp"

#include <string_view>
#include <utility>
#include <vector>

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

NameManager::NameManager() {
  names.resize(MAX_ACTIVE_NODES);
  name_owners.resize(MAX_ACTIVE_NODES, NodeID::INVALID);
}

bool NameManager::has_name(NodeID node_id) const {
  return node_id.is_valid() && node_id.index() < name_owners.size() && name_owners[node_id.index()] == node_id;
}

Result<std::string_view> NameManager::get_name(NodeID node_id) const {
  if (!has_name(node_id)) return mole::fail("Node doesn't have a name");
  return names[node_id.index()];
}

Result<void> NameManager::set_name(NodeID node_id, std::string name) {
  if (!has_name(node_id)) return mole::fail("Node doesn't have a name");

  unlink_name(node_id);
  names[node_id.index()] = std::move(name);
  name_to_nodes[names[node_id.index()]].push_back(node_id);
  
  return mole::ok();
}

std::vector<NodeID> NameManager::get_nodes(std::string_view name) {
  auto it = name_to_nodes.find(name);
  if (it == name_to_nodes.end()) return std::vector<NodeID>();
  return it->second;
}

void NameManager::on_node_require_manager(NodeID node_id) noexcept {
  name_owners[node_id.index()] = node_id;
  names[node_id.index()] = "New Node";
  name_to_nodes[names[node_id.index()]].push_back(node_id);
}

void NameManager::on_node_destroyed(NodeID node_id) noexcept {
  // Also called for nodes without this manager, those have nothing to unlink
  if (!has_name(node_id)) return;

  unlink_name(node_id);
  names[node_id.index()].clear();
  name_owners[node_id.index()] = NodeID::INVALID;
}

void NameManager::on_scene_clear() noexcept {
  for (std::string& name : names) name.clear();
  name_owners.assign(name_owners.size(), NodeID::INVALID);
  name_to_nodes.clear();
}

void NameManager::unlink_name(NodeID node_id) noexcept {
  auto map_it = name_to_nodes.find(names[node_id.index()]);
  if (map_it == name_to_nodes.end()) return;

  std::vector<NodeID>& ids = map_it->second;
  for (size_t i = 0; i < ids.size(); ++i) {
    if (ids[i] == node_id) {
      ids[i] = ids.back(); // swap-and-pop
      ids.pop_back();
      break;
    }
  }
  if (ids.empty()) name_to_nodes.erase(map_it);
}
  
} // mole