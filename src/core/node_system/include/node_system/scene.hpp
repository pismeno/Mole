#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "node_system/inode_manager.hpp"
#include "node_system/inode_resolver.hpp"
#include "node_system/node.hpp"
#include "node_system/node_types.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"
#include "utils/slot_map.hpp"
#include "utils/string_hash.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Logger;
class SceneFactory;

class Scene : public INodeResolver {
  friend class SceneFactory;

public:
  /** @brief Normally created by SceneFactory, which passes its logger. */
  Scene(Logger* logger, std::string scene_type_name);
  ~Scene();

  [[nodiscard]] std::string_view get_scene_type() const noexcept;

  [[nodiscard]] bool is_node_valid(const NodeID node_id) const noexcept;
  /** @brief True if ancestor_id is a strict ancestor (parent, grandparent, ...) of node_id. */
  [[nodiscard]] bool is_ancestor_of(NodeID ancestor_id, NodeID node_id) const noexcept;
  const NodeID get_nodes_parent(const NodeID node_id) const noexcept;
  std::vector<NodeID> get_nodes_children(const NodeID node_id) const noexcept;

  /** @brief Returns every live node that has no parent, in slot order. */
  [[nodiscard]] std::vector<NodeID> get_root_nodes() const;

  /** @brief Returns the node type name of the node, or an empty view if the node is invalid. */
  [[nodiscard]] std::string_view get_node_type(NodeID node_id) const noexcept;
  [[nodiscard]] std::vector<std::string_view> get_node_types() const noexcept;

  /** @brief Returns the managers required by the node's type, or an empty span if the node or type is unknown. */
  [[nodiscard]] std::span<INodeManager* const> get_node_managers(NodeID node_id) const noexcept;

  Result<UUID> get_uuid(NodeID node_id) const override;
  NodeID get_node_by_uuid(const UUID uuid) const override;

  [[nodiscard]] NodeID create_node(NodeID parent_id, std::string_view node_type);
  [[nodiscard]] NodeID create_node(NodeID parent_id, std::string_view node_type, UUID uuid);
  void destroy_node(NodeID node_id);
  /** @brief Moves the node (with its subtree) under new_parent_id, or to the root if new_parent_id is NodeID::INVALID. */
  Result<void> reparent_node(NodeID node_id, NodeID new_parent_id);

  /**
   * @return The highest index part of NodeID of a node that exists.
   */
  [[nodiscard]] uint32_t get_highest_allocated_node_index() const noexcept;

  void update();
  void end_frame();

  void clear_nodes();

  void add_manager(std::unique_ptr<INodeManager> manager);
  void add_node_type(std::string_view node_type, std::span<const std::string> node_managers);

  /** @brief The scene's manager registered under type_id; fails when this scene type has none. */
  [[nodiscard]] Result<std::reference_wrapper<INodeManager>> get_manager_by_name(std::string_view type_id);
  [[nodiscard]] Result<std::reference_wrapper<const INodeManager>> get_manager_by_name(std::string_view type_id) const;

  /** @brief The scene's manager of type T (looked up by T::TYPE_ID); fails when this scene type has none. */
  template <typename T>
  [[nodiscard]] Result<std::reference_wrapper<T>> get_manager() {
    MOLE_TRY_ASSIGN(INodeManager& manager, get_manager_by_name(T::TYPE_ID));
    return std::ref(static_cast<T&>(manager));
  }

  template <typename T>
  [[nodiscard]] Result<std::reference_wrapper<const T>> get_manager() const {
    MOLE_TRY_ASSIGN(const INodeManager& manager, get_manager_by_name(T::TYPE_ID));
    return std::cref(static_cast<const T&>(manager));
  }

  void set_source_asset(AssetHandle<SceneAsset> asset);
  [[nodiscard]] AssetHandle<SceneAsset> get_source_asset() const;

private:
  std::string scene_type_name;

  struct NodeRecord {
    Node node;
    std::string type;
    UUID uuid;
  };

  SlotMap<NodeID, NodeRecord> nodes{MAX_ACTIVE_NODES};
  std::unordered_map<UUID, NodeID> uuid_to_node_id;

  std::unordered_map<std::string, std::unique_ptr<INodeManager>, StringHash, std::equal_to<>> managers_map;
  std::vector<INodeManager*> managers_flat_array;

  struct NodeDefinition {
    std::vector<INodeManager*> managers;
  };

  std::unordered_map<std::string, NodeDefinition, StringHash, std::equal_to<>> node_type_definitions;

  AssetHandle<SceneAsset> source_scene_asset;

  Logger* logger;
};

} // mole
