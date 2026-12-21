#pragma once

#include "node_system/inode_manager.hpp"

#include <cstdint>
#include <limits>
#include <vector>

#include <glm/glm.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <nlohmann/json.hpp>

#include "node_system/inode_resolver.hpp"
#include "node_system/node_types.hpp"
#include "utils/creflector.hpp"
#include "utils/result.hpp"

namespace mole {

using TransformIndex = uint32_t;
inline constexpr TransformIndex invalid_transform_index = (std::numeric_limits<uint32_t>::max)();

class TransformManager : public NodeManager<TransformManager> {
public:
  explicit TransformManager();

  static constexpr const char* TYPE_ID = "transform_manager";

  /**
   * @brief Whether the node has a transform. False for stale IDs (whose slot was reused by a newer node).
   */
  [[nodiscard]] bool has_transform(NodeID node_id) const noexcept;

  /**
   * @brief Gets the global transformation matrix of the given node, this represents scale, translation, shear and rotation.
   * @return identity if the node has no transform (or the ID is stale).
   */
  [[nodiscard]] const glm::mat3x3& get_global_matrix(NodeID node_id) const noexcept;

  /**
   * @brief Gets all the global transformation matrices of all nodes in the scene.
   * @return reference to the vector of matrices, it is indexed by NodeID.index().
   */
  [[nodiscard]] const std::vector<glm::mat3x3>& get_all_matrices() const noexcept;

  Result<void> set_node_position(NodeID node_id, glm::vec2 pos);
  Result<void> set_node_scale(NodeID node_id, glm::vec2 scale);
  Result<void> set_node_shear(NodeID node_id, glm::vec2 shear);
  Result<void> set_node_rotation(NodeID node_id, float rotation);

  /**
   * Sets the parent of the given child node, in this manager, this is needed for mantaining the hierarchy.
   */
  void set_spatial_parent(NodeID child_id, NodeID parent_id) noexcept;
  void remove_from_spatial_parent(NodeID child_id) noexcept;

  void on_update() noexcept override;
  void on_node_destroyed(NodeID node_id) noexcept override;
  void on_frame_end() noexcept override;
  void on_node_require_manager(NodeID node_id) noexcept override;
  void on_node_reparented(NodeID node_id, NodeID new_parent_id, NodeID old_parent_id) noexcept override;
  void on_scene_clear() noexcept override;

  template<CReflector TReflector>
  void reflect(NodeID node_id, TReflector& re, INodeResolver& node_resolver) {
    TransformInfo* transform = find_transform(node_id);
    if (!transform) return;

    serialize(re, "position", transform->local_position);
    serialize(re, "scale", transform->local_scale);
    serialize(re, "shear", transform->local_shear);
    serialize(re, "rotation", transform->local_rotation);

    if constexpr (!TReflector::is_writing()) {
      transform->is_dirty = true;
      mark_spatial_children_dirty(node_id);
    }
  }
private:
  /**
   * @brief private information for nodes
   */
  struct TransformInfo {
    glm::vec2 local_position = {0.0f, 0.0f};
    glm::vec2 local_scale = {1.0f, 1.0f};
    glm::vec2 local_shear = {0.0f, 0.0f};
    float local_rotation = 0.0f;

    NodeID node_id = NodeID::INVALID; // Full ID (with generation) of the owning node, INVALID once destroyed
    uint32_t parent_idx = NodeID::INVALID.index();
    uint32_t first_child_idx = NodeID::INVALID.index();
    uint32_t next_sibling_idx = NodeID::INVALID.index();

    bool is_dirty = true;
  };

  /**
   * @brief Slot-only lookup for the internal hierarchy links, which store bare slot indices. Doesn't check generations.
   */
  TransformInfo* get_transform(uint32_t node_idx);
  /**
   * @brief Lookup for NodeIDs coming from outside, nullptr if the node has no transform or the ID is stale.
   */
  TransformInfo* find_transform(NodeID node_id);
  void update_node_hierarchy(NodeID node_id, const glm::mat3& parent_global_mat);
  void mark_spatial_children_dirty(NodeID parent_id);

  void detach_from_old_logical_parent(NodeID node_id, NodeID old_parent_id) noexcept;
  void attach_to_new_logical_parent(NodeID node_id, NodeID new_parent_id) noexcept;
  [[nodiscard]] NodeID find_nearest_spatial_parent(NodeID node_id) const noexcept;
  /// Walks down the logical subtree to bind any descendants with a transform to the new spatial parent
  void relink_spatial_children_to_new_parent(NodeID start_node_id, NodeID new_spatial_parent) noexcept;

  std::vector<uint32_t> logical_node_parents;
  std::vector<std::vector<uint32_t>> logical_children;

  std::vector<TransformInfo> transforms;           // Indexed by NodeID
  std::vector<glm::mat3x3> global_matrices;      // Sorted hierarchically by tree depth
  std::vector<TransformIndex> node_to_transform; // The Lookup Table: index is NodeID, value is TransformIndex
};

} // mole
