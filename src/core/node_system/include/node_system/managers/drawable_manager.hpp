#pragma once

#include "node_system/inode_manager.hpp"

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/vec2.hpp>
#include <nlohmann/json.hpp>

#include "node_system/inode_resolver.hpp"
#include "node_system/node_types.hpp"
#include "osal/logger.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material_pool.hpp"
#include "resources/material_types.hpp"
#include "utils/creflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

struct Drawable {
  bool is_visible = false;

  glm::vec2 size = {1.0f, 1.0f};
  MaterialID material_id = MaterialID::INVALID;
  uint32_t z_index = 0;
};

struct NodeSystemContext;

class DrawableManager : public NodeManager<DrawableManager> {
public:
  explicit DrawableManager(const NodeSystemContext& context);

  static constexpr const char* TYPE_ID = "drawable_manager";

  /**
   * @brief Whether the node has a drawable (visible or not). False for stale IDs (whose slot was reused by a newer node).
   */
  [[nodiscard]] bool has_drawable(NodeID node_id) const noexcept;

  /**
   * Gets the draw information of the given node.
   * @param node_id ID of the node to get the draw information for.
   * @return Drawable struct tied to this node, or a default (invisible) Drawable if it has none or the ID is stale.
   */
  [[nodiscard]] Drawable get_drawable(NodeID node_id) const noexcept;

  /**
   * Gets all the draw information of all nodes in the scene.
   * @return reference to the vector of drawables, it is indexed by NodeID.index().
   */
  [[nodiscard]] const std::vector<Drawable>& get_all_drawables() const noexcept;

  Result<void> set_node_visible(NodeID node_id, bool visible);
  Result<void> set_node_size(NodeID node_id, glm::vec2 size);
  Result<void> set_node_material(NodeID node_id, MaterialID material_id);
  Result<void> set_node_z_index(NodeID node_id, uint32_t z_index);

  void on_node_destroyed(NodeID node_id) noexcept override;
  void on_node_require_manager(NodeID node_id) noexcept override;
  void on_scene_clear() noexcept override;

  template <CReflector TReflector>
  void reflect(NodeID node_id, TReflector& re, INodeResolver& node_resolver) {
    if (!has_drawable(node_id)) return;
    Drawable& drawable = drawables[node_id.index()];

    serialize(re, "visible", drawable.is_visible);
    serialize(re, "size", drawable.size);
    serialize(re, "z_index", drawable.z_index);

    if constexpr (TReflector::is_writing()) {
      UUID mat_uuid{};
      if (drawable.material_id != MaterialID::INVALID) {
        auto r_uuid = material_pool->get_uuid(drawable.material_id);
        if (r_uuid) {
          mat_uuid = r_uuid.value();
        }
      }
      AssetRef material{
        .uuid = mat_uuid,
        .type = EAssetType::Material
      };
      serialize(re, "material", material);
    } else {
      AssetRef material{
        .type = EAssetType::Material
      };
      serialize(re, "material", material);
      drawable.material_id = MaterialID::INVALID;
      if (!material.uuid.is_nil()) {
        // A missing material comes back as a handle to its fallback (acquire_or_fallback logs that), so add only fails
        // for a null handle
        AssetHandle<MaterialAsset> material_asset = asset_manager->acquire_or_fallback<MaterialAsset>(material.uuid);
        auto r_mat_id = material_pool->add(material_asset);
        if (r_mat_id) {
          drawable.material_id = r_mat_id.value();
        } else {
          logger->error(r_mat_id.failure(), "Failed to add material {} to the material pool", material.uuid.to_string());
        }
      }
    }
  }

private:
  std::vector<Drawable> drawables;
  std::vector<NodeID> drawable_owners; // Indexed by NodeID.index(), the full ID (with generation) of the node, INVALID if none

  MaterialPool* material_pool;
  AssetManager* asset_manager;
  Logger* logger;
};

} // mole
