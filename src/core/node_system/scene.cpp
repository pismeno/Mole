#include "node_system/scene.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "node_system/inode_manager.hpp"
#include "node_system/node.hpp"
#include "node_system/node_types.hpp"
#include "osal/logger.hpp"

namespace mole {

Scene::Scene(Logger* logger, std::string scene_type_name) :
  scene_type_name(std::move(scene_type_name)),
  logger(logger) {}

Scene::~Scene() = default;

Result<std::reference_wrapper<INodeManager>> Scene::get_manager_by_name(std::string_view type_id) {
  auto it = managers_map.find(type_id);
  if (it == managers_map.end()) return mole::fail(std::format("Unknown manager '{}' in scene type '{}'", type_id, scene_type_name));
  return std::ref(*it->second);
}

Result<std::reference_wrapper<const INodeManager>> Scene::get_manager_by_name(std::string_view type_id) const {
  auto it = managers_map.find(type_id);
  if (it == managers_map.end()) return mole::fail(std::format("Unknown manager '{}' in scene type '{}'", type_id, scene_type_name));
  return std::cref(*it->second);
}

[[nodiscard]] bool Scene::is_node_valid(NodeID node_id) const noexcept {
  return nodes.contains(node_id);
}

bool Scene::is_ancestor_of(NodeID ancestor_id, NodeID node_id) const noexcept {
  const NodeRecord* record = nodes.get(node_id);
  while (record) {
    const NodeID parent_id = record->node.parent_id;
    if (parent_id == ancestor_id) return parent_id.is_valid();
    record = nodes.get(parent_id);
  }
  return false;
}

[[nodiscard]] const NodeID Scene::get_nodes_parent(NodeID node_id) const noexcept {
  const NodeRecord* record = nodes.get(node_id);
  return record ? record->node.parent_id : NodeID::INVALID;
}

[[nodiscard]] std::vector<NodeID> Scene::get_nodes_children(NodeID node_id) const noexcept {
  const NodeRecord* record = nodes.get(node_id);
  return record ? record->node.children_ids : std::vector<NodeID>{};
}

std::vector<NodeID> Scene::get_root_nodes() const {
  std::vector<NodeID> roots;
  nodes.for_each([&roots](NodeID node_id, const NodeRecord& record) {
    if (!record.node.parent_id.is_valid()) {
      roots.push_back(node_id);
    }
  });
  return roots;
}

std::string_view Scene::get_node_type(NodeID node_id) const noexcept {
  const NodeRecord* record = nodes.get(node_id);
  return record ? std::string_view(record->type) : std::string_view{};
}

std::vector<std::string_view> Scene::get_node_types() const noexcept {
  std::vector<std::string_view> keys;
  keys.reserve(node_type_definitions.size());
  for (const auto& [name, def] : node_type_definitions) keys.emplace_back(name);
  return std::move(keys);
}

std::span<INodeManager* const> Scene::get_node_managers(NodeID node_id) const noexcept {
  const NodeRecord* record = nodes.get(node_id);
  if (!record) return {};

  auto type_it = node_type_definitions.find(record->type);
  if (type_it == node_type_definitions.end()) return {};

  return type_it->second.managers;
}

Result<UUID> Scene::get_uuid(NodeID node_id) const {
  const NodeRecord* record = nodes.get(node_id);
  if (!record) {
    return mole::fail("Node ID is not valid");
  }
  return record->uuid;
}

NodeID Scene::get_node_by_uuid(const UUID uuid) const {
  auto it = uuid_to_node_id.find(uuid);
  if (it != uuid_to_node_id.end()) {
    if (is_node_valid(it->second)) {
      return it->second;
    }
  }

  return NodeID::INVALID;
}

[[nodiscard]] NodeID Scene::create_node(NodeID parent_id, std::string_view node_type) {
  return create_node(parent_id, node_type, UUID::generate_v4());
}

[[nodiscard]] NodeID Scene::create_node(NodeID parent_id, std::string_view node_type, UUID uuid) {
  if (uuid.is_nil() || uuid_to_node_id.contains(uuid)) {
    return NodeID::INVALID;
  }

  NodeID new_id = nodes.insert(NodeRecord{
    .type = std::string(node_type),
    .uuid = uuid
  });
  if (new_id == NodeID::INVALID) {
    return NodeID::INVALID;
  }
  NodeRecord& record = *nodes.get(new_id);
  record.node.id = new_id;
  record.node.parent_id = NodeID::INVALID;
  uuid_to_node_id[uuid] = new_id;

  for (auto& manager : managers_flat_array) {
    manager->on_node_created(new_id);
  }

  auto type_it = node_type_definitions.find(node_type);
  if (type_it != node_type_definitions.end()) {
    for (const auto& manager : type_it->second.managers) {
      manager->on_node_require_manager(new_id);
    }
  }

  if (parent_id != NodeID::INVALID && parent_id != new_id) {
    auto r_reparent = reparent_node(new_id, parent_id);
    if (!r_reparent) logger->warn(r_reparent.failure(), "Node {} created at the root instead", uuid.to_string());
  }

  return new_id;
}

void Scene::destroy_node(NodeID node_id) {
  NodeRecord* record = nodes.get(node_id);
  if (!record) return;

  const NodeID parent_id = record->node.parent_id;
  if (NodeRecord* parent = nodes.get(parent_id)) {
    auto& siblings = parent->node.children_ids;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), node_id), siblings.end());
  }

  std::vector<NodeID> children_to_kill = record->node.children_ids;
  for (NodeID child_id : children_to_kill) {
    destroy_node(child_id);
  }

  for (auto& manager : managers_flat_array) {
    manager->on_node_destroyed(node_id);
  }

  std::optional<NodeRecord> dead = nodes.erase(node_id);
  if (dead) {
    uuid_to_node_id.erase(dead->uuid);
  }
}

void Scene::clear_nodes() {
  for (auto& manager : managers_flat_array) {
    manager->on_scene_clear();
  }

  nodes.clear();
  uuid_to_node_id.clear();
}

Result<void> Scene::reparent_node(NodeID node_id, NodeID new_parent_id) {
  if (node_id == new_parent_id) return mole::fail("Cannot parent a node to itself");
  if (!is_node_valid(node_id)) return mole::fail("Cannot reparent: child node is invalid or already destroyed");

  const bool to_root = new_parent_id == NodeID::INVALID;
  if (!to_root && !is_node_valid(new_parent_id)) return mole::fail("Cannot reparent: target parent node is invalid or already destroyed");
  if (!to_root && is_ancestor_of(node_id, new_parent_id)) return mole::fail("Cannot reparent a node under its own descendant");

  Node* child = &nodes.get(node_id)->node;
  const NodeID old_parent_id = child->parent_id;
  if (old_parent_id == new_parent_id) return mole::ok();

  if (NodeRecord* old_parent = nodes.get(old_parent_id)) {
    auto& siblings = old_parent->node.children_ids;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), node_id), siblings.end());
  }

  child->parent_id = new_parent_id;
  if (!to_root) nodes.get(new_parent_id)->node.children_ids.push_back(node_id);

  for (auto& manager : managers_flat_array) {
    manager->on_node_reparented(node_id, new_parent_id, old_parent_id);
  }

  return mole::ok();
}

void Scene::end_frame() {
  for (auto& manager : managers_flat_array) {
    manager->on_frame_end();
  }
}

void Scene::update() {
  for (auto& manager : managers_flat_array) {
    manager->on_update();
  }
}

void Scene::add_manager(std::unique_ptr<INodeManager> manager) {
  std::string manager_name = manager->get_name();
  if (managers_map.find(manager_name) != managers_map.end()) {
    logger->error("A manager with the name '{}' is already registered", manager_name);
    return;
  }

  managers_flat_array.push_back(manager.get());
  managers_map[manager_name] = std::move(manager);
}

void Scene::add_node_type(std::string_view node_type, std::span<const std::string> node_managers) {
  if (node_type_definitions.find(node_type) != node_type_definitions.end()) {
    logger->error("A node type with the name '{}' is already registered", node_type);
    return;
  }

  NodeDefinition node_definition;

  for (auto& manager_name : node_managers) {
    auto manager_it = managers_map.find(manager_name);
    if (manager_it == managers_map.end()) {
      logger->error("Node type '{}' requires manager '{}' which is not registered", node_type, manager_name);
      return;
    }

    node_definition.managers.push_back(manager_it->second.get());
  }

  node_type_definitions.emplace(node_type, std::move(node_definition));
}

void Scene::set_source_asset(AssetHandle<SceneAsset> asset) { source_scene_asset = std::move(asset); }

AssetHandle<SceneAsset> Scene::get_source_asset() const { return source_scene_asset; }

std::string_view Scene::get_scene_type() const noexcept { return scene_type_name; }

uint32_t Scene::get_highest_allocated_node_index() const noexcept { return nodes.slot_count(); }

} // mole
