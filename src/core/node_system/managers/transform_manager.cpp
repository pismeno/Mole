#include "node_system/managers/transform_manager.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <nlohmann/json.hpp>

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

TransformManager::TransformManager() {
  global_matrices.resize(MAX_ACTIVE_NODES, glm::mat3x3(1.0f));
  node_to_transform.resize(MAX_ACTIVE_NODES, invalid_transform_index);
  transforms.reserve(MAX_ACTIVE_NODES);

  logical_node_parents.resize(MAX_ACTIVE_NODES, NodeID::INVALID.index());
  logical_children.resize(MAX_ACTIVE_NODES);
}

Result<void> TransformManager::set_node_position(NodeID node_id, glm::vec2 pos) {
  TransformInfo* transform = find_transform(node_id);

  if (!transform) {
    return mole::fail("Transform not found");
  }

  transform->local_position = pos;
  mark_spatial_children_dirty(node_id);

  return mole::ok();
}

Result<void> TransformManager::set_node_scale(NodeID node_id, glm::vec2 scale) {
  TransformInfo* transform = find_transform(node_id);

  if (!transform) {
    return mole::fail("Transform not found");
  }

  transform->local_scale = scale;
  mark_spatial_children_dirty(node_id);

  return mole::ok();
}

Result<void> TransformManager::set_node_shear(NodeID node_id, glm::vec2 shear) {
  TransformInfo* transform = find_transform(node_id);

  if (!transform) {
    return mole::fail("Transform not found");
  }

  transform->local_shear = shear;
  mark_spatial_children_dirty(node_id);

  return mole::ok();
}

Result<void> TransformManager::set_node_rotation(NodeID node_id, float rotation) {
  TransformInfo* transform = find_transform(node_id);

  if (!transform) {
    return mole::fail("Transform not found");
  }

  transform->local_rotation = rotation;
  mark_spatial_children_dirty(node_id);

  return mole::ok();
}

void TransformManager::mark_spatial_children_dirty(NodeID parent_id) {
  TransformInfo* parent = find_transform(parent_id);

  if (!parent) return;

  parent->is_dirty = true;
  uint32_t current_child_idx = parent->first_child_idx;

  while (current_child_idx != NodeID::INVALID.index()) {
    TransformInfo* child = get_transform(current_child_idx);
    if (child) {
      // Recursive call for grandchildren
      mark_spatial_children_dirty(child->node_id);

      // Move sideways to the next sibling
      current_child_idx = child->next_sibling_idx;
    } else {
      break; // Hit a Ghost or invalid ID
    }
  }
}

bool TransformManager::has_transform(NodeID node_id) const noexcept {
  if (node_id.index() >= node_to_transform.size()) return false;
  TransformIndex index = node_to_transform[node_id.index()];
  return index != invalid_transform_index && transforms[index].node_id == node_id;
}

TransformManager::TransformInfo* TransformManager::find_transform(NodeID node_id) {
  TransformInfo* transform = get_transform(node_id.index());
  if (!transform || transform->node_id != node_id) return nullptr;
  return transform;
}

TransformManager::TransformInfo* TransformManager::get_transform(uint32_t node_idx) {
  if (node_idx >= node_to_transform.size()) {
    return nullptr;
  }

  TransformIndex index = node_to_transform[node_idx];
  if (index == invalid_transform_index || index >= transforms.size()) {
    return nullptr;
  }

  return &transforms[index];
}

void TransformManager::on_update() noexcept {
  for (size_t i = 0; i < transforms.size(); i++) {
    if (transforms[i].parent_idx == NodeID::INVALID.index() && transforms[i].node_id.is_valid()) {
      update_node_hierarchy(transforms[i].node_id, glm::mat3(1.0f));
    }
  }
}

void TransformManager::on_node_require_manager(NodeID node_id) noexcept {
  transforms.emplace_back();
  transforms.back().node_id = node_id;

  global_matrices[node_id.index()] = glm::mat3(1.0f);

  node_to_transform[node_id.index()] = transforms.size() - 1;
}

void TransformManager::update_node_hierarchy(NodeID node_id, const glm::mat3& parent_global_mat) {
  TransformInfo* transform = find_transform(node_id);
  if (!transform) return;

  uint32_t idx = node_id.index();
  glm::mat3 my_global_mat;

  if (transform->is_dirty) {
    float cos = std::cos(transform->local_rotation);
    float sin = std::sin(transform->local_rotation);

    float sx = transform->local_scale.x;
    float sy = transform->local_scale.y;
    float shx = transform->local_shear.x;
    float shy = transform->local_shear.y;

    glm::mat3 local_mat(sx * (cos - sin * shy), sx * (sin + cos * shy), 0.0f, sy * (cos * shx - sin), sy * (sin * shx + cos), 0.0f, transform->local_position.x, transform->local_position.y, 1.0f);

    my_global_mat = parent_global_mat * local_mat;

    global_matrices[idx] = my_global_mat;
    transform->is_dirty = false;
  } else {
    my_global_mat = global_matrices[idx];
  }

  // Recurse to children
  uint32_t child_idx = transform->first_child_idx;
  while (child_idx != NodeID::INVALID.index()) {
    TransformInfo* child_transform = get_transform(child_idx);
    if (!child_transform) break;
    update_node_hierarchy(child_transform->node_id, my_global_mat);
    child_idx = child_transform->next_sibling_idx;
  }
}

void TransformManager::on_node_destroyed(NodeID node_id) noexcept {
  uint32_t idx = node_id.index();

  // Detach from the logical parent using the helper
  if (idx < logical_node_parents.size()) {
    uint32_t old_parent_idx = logical_node_parents[idx];
    if (old_parent_idx != NodeID::INVALID.index()) {
      detach_from_old_logical_parent(node_id, NodeID::from(old_parent_idx, 0));
    }
    // Clear the parent tracker for this recycled ID
    logical_node_parents[idx] = NodeID::INVALID.index();
  }

  // Clear its own logical children
  if (idx < logical_children.size()) {
    logical_children[idx].clear();
  }

  // If this node isn't tracked by this manager, return here
  if (!has_transform(node_id)) return;

  // Existing spatial cleanup
  remove_from_spatial_parent(node_id);
  TransformIndex index = node_to_transform[idx];
  transforms[index].node_id = NodeID::INVALID;
  node_to_transform[idx] = invalid_transform_index;
}

void TransformManager::on_frame_end() noexcept {
  size_t write_idx = 0;
  for (size_t read_idx = 0; read_idx < transforms.size(); ++read_idx) {
    if (transforms[read_idx].node_id.is_valid()) {
      if (write_idx != read_idx) {
        transforms[write_idx] = transforms[read_idx];
      }
      write_idx++;
    }
  }

  transforms.resize(write_idx);

  std::fill(node_to_transform.begin(), node_to_transform.end(), invalid_transform_index);
  for (size_t i = 0; i < transforms.size(); ++i) {
    node_to_transform[transforms[i].node_id.index()] = i;
  }
}

void TransformManager::remove_from_spatial_parent(NodeID child_id) noexcept {
  TransformInfo* child = find_transform(child_id);
  if (!child || child->parent_idx == NodeID::INVALID.index()) return;

  TransformInfo* parent = get_transform(child->parent_idx);
  if (!parent) return;

  // If this child is the first child, just point the parent to the next sibling
  if (parent->first_child_idx == child_id.index()) {
    parent->first_child_idx = child->next_sibling_idx;
  } else {
    // Otherwise, find the sibling immediately BEFORE this child, and patch the link
    uint32_t current_sibling_idx = parent->first_child_idx;
    while (current_sibling_idx != NodeID::INVALID.index()) {
      TransformInfo* sibling = get_transform(current_sibling_idx);
      if (!sibling) break;

      if (sibling->next_sibling_idx == child_id.index()) {
        sibling->next_sibling_idx = child->next_sibling_idx; // Bypass the removed child
        break;
      }
      current_sibling_idx = sibling->next_sibling_idx;
    }
  }

  // Clear the child's links
  child->parent_idx = NodeID::INVALID.index();
  child->next_sibling_idx = NodeID::INVALID.index();

  mark_spatial_children_dirty(child_id);
}

void TransformManager::set_spatial_parent(NodeID child_id, NodeID parent_id) noexcept {
  TransformInfo* child = find_transform(child_id);
  if (!child) return;

  // Unlink from current parent to avoid corrupting the list
  if (child->parent_idx != NodeID::INVALID.index()) {
    remove_from_spatial_parent(child_id);
  }

  // Link to new parent
  if (parent_id != NodeID::INVALID) {
    TransformInfo* parent = find_transform(parent_id);
    if (parent) {
      child->parent_idx = parent_id.index();
      child->next_sibling_idx = parent->first_child_idx;
      parent->first_child_idx = child_id.index();
    }
  }

  mark_spatial_children_dirty(child_id);
}

void TransformManager::detach_from_old_logical_parent(NodeID node_id, NodeID old_parent_id) noexcept {
  // The node had no previous parent, so there is nothing to detach
  if (old_parent_id == NodeID::INVALID) return;

  // The parent index is out of bounds, so we safely bail out
  if (old_parent_id.index() >= logical_children.size()) return;

  auto& siblings = logical_children[old_parent_id.index()];
  siblings.erase(std::remove(siblings.begin(), siblings.end(), node_id.index()), siblings.end());
}

void TransformManager::attach_to_new_logical_parent(NodeID node_id, NodeID new_parent_id) noexcept {
  // The node is becoming a root, so there is no new parent array to update
  if (new_parent_id == NodeID::INVALID) return;

  // The parent index is out of bounds, so we safely bail out
  if (new_parent_id.index() >= logical_children.size()) return;

  logical_children[new_parent_id.index()].push_back(node_id.index());
}

NodeID TransformManager::find_nearest_spatial_parent(NodeID node_id) const noexcept {
  uint32_t current_logical = logical_node_parents[node_id.index()];

  while (current_logical != NodeID::INVALID.index()) {
    // We found a node with a transform going up the chain, so this is our target (the logical links are bare slot
    // indices, the full ID comes from the transform)
    TransformIndex index = node_to_transform[current_logical];
    if (index != invalid_transform_index) {
      return transforms[index].node_id;
    }

    current_logical = logical_node_parents[current_logical];
  }

  return NodeID::INVALID;
}

void TransformManager::relink_spatial_children_to_new_parent(NodeID logical_root, NodeID new_spatial_parent) noexcept {
  std::vector<uint32_t> search_stack = {logical_root.index()};

  while (!search_stack.empty()) {
    uint32_t current_idx = search_stack.back();
    search_stack.pop_back();

    // The current index is out of bounds, so we skip it and continue processing the stack
    if (current_idx >= logical_children.size()) continue;

    for (uint32_t child_idx : logical_children[current_idx]) {
      // We hit a spatial child, so we link it up and skip exploring its subtree
      // because this child now acts as a spatial shield for its own children
      if (TransformInfo* child = get_transform(child_idx)) {
        set_spatial_parent(child->node_id, new_spatial_parent);
        continue;
      }

      // This is just another logical passthrough node, so we queue it up to search its children next
      search_stack.push_back(child_idx);
    }
  }
}

void TransformManager::on_node_reparented(NodeID node_id, NodeID new_parent_id, NodeID old_parent_id) noexcept {
  // First, we update the purely logical topology arrays so our hierarchy is in a valid state
  detach_from_old_logical_parent(node_id, old_parent_id);
  attach_to_new_logical_parent(node_id, new_parent_id);

  logical_node_parents[node_id.index()] = (new_parent_id != NodeID::INVALID) ? new_parent_id.index() : NodeID::INVALID.index();

  // Next, we walk UP the logical tree to figure out what spatial transform we actually belong to
  NodeID nearest_spatial_parent = find_nearest_spatial_parent(node_id);

  // Now if our current node has a Transform, we link them up and stop here
  if (has_transform(node_id)) {
    set_spatial_parent(node_id, nearest_spatial_parent);
    return;
  }

  // The reparented node was purely logical, so we walk DOWN to update any spatial children that were relying on it
  relink_spatial_children_to_new_parent(node_id, nearest_spatial_parent);
}

void TransformManager::on_scene_clear() noexcept {
  transforms.clear();
  std::fill(node_to_transform.begin(), node_to_transform.end(), invalid_transform_index);

  // Wipe logical tracking
  std::fill(logical_node_parents.begin(), logical_node_parents.end(), NodeID::INVALID.index());
  for (auto& children : logical_children) {
    children.clear();
  }
}

const glm::mat3x3& TransformManager::get_global_matrix(NodeID node_id) const noexcept {
  static const glm::mat3x3 IDENTITY(1.0f);
  if (!has_transform(node_id)) return IDENTITY;
  return global_matrices[node_id.index()];
}

const std::vector<glm::mat3x3>& TransformManager::get_all_matrices() const noexcept { return global_matrices; }

} // mole
