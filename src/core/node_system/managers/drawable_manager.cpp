#include "node_system/managers/drawable_manager.hpp"

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <nlohmann/json.hpp>

#include "node_system/node_system_context.hpp"
#include "node_system/node_types.hpp"
#include "osal/os_context.hpp"
#include "resources/material_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"

namespace mole {

DrawableManager::DrawableManager(const NodeSystemContext& context) :
  material_pool(context.resources_context->material_pool),
  asset_manager(context.resources_context->asset_manager),
  logger(context.resources_context->os_context->logger) {
  drawables.resize(MAX_ACTIVE_NODES, Drawable{});
  drawable_owners.resize(MAX_ACTIVE_NODES, NodeID::INVALID);
}

void DrawableManager::on_node_destroyed(NodeID node_id) noexcept {
  // Also called for nodes without this manager, those have nothing to clear
  if (!has_drawable(node_id)) return;

  drawables[node_id.index()].is_visible = false;
  drawable_owners[node_id.index()] = NodeID::INVALID;
}

void DrawableManager::on_node_require_manager(NodeID node_id) noexcept {
  drawable_owners[node_id.index()] = node_id;
  drawables[node_id.index()] = Drawable{
      .is_visible = true,
      .size = {1.0f, 1.0f},
      .material_id = MaterialID::INVALID,
      .z_index = 0,
  };
}

void DrawableManager::on_scene_clear() noexcept {
  for (Drawable& drawable : drawables) {
    drawable.is_visible = false;
  }
  drawable_owners.assign(drawable_owners.size(), NodeID::INVALID);
}

Result<void> DrawableManager::set_node_visible(NodeID node_id, bool visible) {
  if (!has_drawable(node_id)) return mole::fail("Node has no drawable");

  drawables[node_id.index()].is_visible = visible;
  return mole::ok();
}

Result<void> DrawableManager::set_node_size(NodeID node_id, glm::vec2 size) {
  if (!has_drawable(node_id)) return mole::fail("Node has no drawable");

  drawables[node_id.index()].size = size;
  return mole::ok();
}

Result<void> DrawableManager::set_node_material(NodeID node_id, MaterialID material_id) {
  if (!has_drawable(node_id)) return mole::fail("Node has no drawable");

  drawables[node_id.index()].material_id = material_id;
  return mole::ok();
}

Result<void> DrawableManager::set_node_z_index(NodeID node_id, uint32_t z_index) {
  if (!has_drawable(node_id)) return mole::fail("Node has no drawable");

  drawables[node_id.index()].z_index = z_index;
  return mole::ok();
}

bool DrawableManager::has_drawable(NodeID node_id) const noexcept {
  return node_id.is_valid() && node_id.index() < drawable_owners.size() && drawable_owners[node_id.index()] == node_id;
}

Drawable DrawableManager::get_drawable(NodeID node_id) const noexcept {
  if (!has_drawable(node_id)) return Drawable{};
  return drawables[node_id.index()];
}

const std::vector<Drawable>& DrawableManager::get_all_drawables() const noexcept { return drawables; }

} // mole
