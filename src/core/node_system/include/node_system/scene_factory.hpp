#pragma once

#include <algorithm>
#include <concepts>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "node_system/manager_list.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/inode_manager.hpp"
#include "node_system/manager_reflector_binder.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/scene.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/creflector.hpp"
#include "utils/result.hpp"

namespace mole {

class AssetManager;
class MaterialPool;
class IFileSystem;
class Logger;
struct NodeSystemContext;

using ManagerFactory = std::function<std::unique_ptr<INodeManager>()>;

/**
 * @brief Factory class for creating scenes.
 */
class SceneFactory {
public:
  ~SceneFactory();

  /**
   * @brief Loads scene definitions from a json source, into this instance of SceneFactory.
   */
  Result<void> load_scene_definitions_from(const std::string_view definitions_source);

  /**
   * @brief Loads node definitions from a json source, into this instance of SceneFactory.
   */
  Result<void> load_node_definitions_from(const std::string_view definitions_source);

  /**
   * @brief Creates a scene of the given type, this method looks up scene types in this instance of SceneFactory.
   * @param scene_type the string id of the scene type to create.
   */
  Result<std::unique_ptr<Scene>> create_scene(const std::string& scene_type) const;

  /**
   * @brief Instantiates a scene from a cooked SceneAsset.
   */
  Result<std::unique_ptr<Scene>> instantiate_scene(AssetHandle<SceneAsset> scene_asset) const;

  /**
   * @brief Serializes a scene (including its scene_type header) into a writing reflector.
   * Nodes are written depth-first in pre-order, so every parent precedes its children and siblings keep their order.
   */
  template <CReflector TReflector>
  requires(TReflector::is_writing())
  Result<void> save_scene(TReflector& re, const Scene& scene) const {
    auto binder = manager_reflector_binder_factory->create_binder<TReflector>();

    // Write scene_type header
    std::string scene_type = scene.scene_type_name;
    serialize(re, "scene_type", scene_type);

    // load_scene rebuilds children_ids in file order, so slot order would lose the sibling order after reparents
    std::vector<NodeID> ordered_nodes;
    std::vector<NodeID> stack = scene.get_root_nodes();
    std::reverse(stack.begin(), stack.end());
    while (!stack.empty()) {
      NodeID current = stack.back();
      stack.pop_back();
      ordered_nodes.push_back(current);

      // Push children reversed so they pop in their original order
      const std::vector<NodeID>& children = scene.nodes.get(current)->node.get_children_ids();
      stack.insert(stack.end(), children.rbegin(), children.rend());
    }

    uint32_t node_count = static_cast<uint32_t>(ordered_nodes.size());
    re.begin_array("nodes", node_count);

    for (NodeID current : ordered_nodes) {
      re.begin_object(nullptr);

      MOLE_TRY_ASSIGN(UUID saved_uuid, scene.get_uuid(current));
      UUID saved_parent_uuid{};

      NodeID parent = scene.get_nodes_parent(current);
      if (parent.is_valid()) {
        MOLE_TRY_ASSIGN(saved_parent_uuid, scene.get_uuid(parent), "parent of node {}", saved_uuid.to_string());
      }

      std::string node_type_str = scene.nodes.get(current)->type;

      serialize(re, "id", saved_uuid);
      serialize(re, "parent_id", saved_parent_uuid);
      serialize(re, "node_type", node_type_str);

      re.begin_object("managers");
      auto def_it = scene.node_type_definitions.find(node_type_str);
      if (def_it != scene.node_type_definitions.end()) {
        for (INodeManager* mgr : def_it->second.managers) {
          if (const auto* entry = binder->get_entry(mgr->get_name())) {
            re.begin_object(entry->type_id);
            // Note: binder's reflect takes non-const Scene& as INodeResolver,
            // const_cast is safe here since TReflector::is_writing() is true.
            entry->reflect(mgr, current, re, const_cast<Scene&>(scene));
            re.end_object();
          }
        }
      }
      re.end_object(); // managers
      re.end_object(); // node
    }

    re.end_array(); // nodes
    return mole::ok();
  }

  /**
   * @brief Deserializes a scene from a reading reflector, automatically instantiating
   *        the correct scene type and managers.
   */
  template <CReflector TReflector>
  requires(!TReflector::is_writing())
  Result<std::unique_ptr<Scene>> load_scene(TReflector& re) const {
    auto binder = manager_reflector_binder_factory->create_binder<TReflector>();

    // Read scene_type first and construct the properly configured Scene
    std::string scene_type;
    serialize(re, "scene_type", scene_type);

    auto scene_res = create_scene(scene_type);
    if (!scene_res) {
      return scene_res;
    }
    std::unique_ptr<Scene> scene = std::move(scene_res).value();

    // Read nodes array
    uint32_t node_count = 0;
    re.begin_array("nodes", node_count);

    struct PendingParent {
      NodeID child;
      UUID saved_parent_uuid;
    };
    std::vector<PendingParent> pending_parents;
    std::unordered_map<UUID, NodeID> uuid_remapping_table;

    for (uint32_t i = 0; i < node_count; ++i) {
      re.begin_object(nullptr);

      UUID saved_uuid{};
      UUID saved_parent_uuid{};
      std::string node_type_str;

      serialize(re, "id", saved_uuid);
      serialize(re, "parent_id", saved_parent_uuid);
      serialize(re, "node_type", node_type_str);

      // Preserve the serialized UUID on the newly created node
      NodeID runtime_node = scene->create_node(NodeID::INVALID, node_type_str, saved_uuid);
      uuid_remapping_table[saved_uuid] = runtime_node;

      if (!saved_parent_uuid.is_nil()) {
        pending_parents.push_back({runtime_node, saved_parent_uuid});
      }

      re.begin_object("managers");
      auto def_it = scene->node_type_definitions.find(node_type_str);
      if (def_it != scene->node_type_definitions.end()) {
        for (INodeManager* mgr : def_it->second.managers) {
          if (const auto* entry = binder->get_entry(mgr->get_name())) {
            re.begin_object(entry->type_id);
            entry->reflect(mgr, runtime_node, re, *scene);
            re.end_object();
          }
        }
      }
      re.end_object(); // managers
      re.end_object(); // node
    }

    re.end_array(); // nodes

    // Reconstruct hierarchy
    for (const auto& pending : pending_parents) {
      auto it = uuid_remapping_table.find(pending.saved_parent_uuid);
      if (it != uuid_remapping_table.end()) {
        MOLE_TRY(scene->reparent_node(pending.child, it->second), "parent {}", pending.saved_parent_uuid.to_string());
      }
    }

    return scene;
  }

  /**
   * @brief Registers multiple managers for this SceneFactory instance (calls ::register_manager() for each of them)
   * @note Asserts that each manager's TYPE_ID must be unique.
   */
  template <std::derived_from<INodeManager>... TManagers>
  void register_managers() {
    (register_manager<TManagers>(), ...);
  }

  /**
   * @brief Registers multiple managers for this SceneFactory instance (calls ::register_manager() for each of them)
   * @note Asserts that each manager's TYPE_ID must be unique.
   */
  template <std::derived_from<INodeManager>... TManagers>
  void register_managers(ManagerList<TManagers...> manager_list) {
    (register_manager<TManagers>(), ...);
  }

  /**
   * @brief Registers multiple managers for this SceneFactory instance (calls ::register_manager() for each of them)
   * @note Asserts that each manager's TYPE_ID must be unique.
   */
  template <CManagerList TList>
  void register_managers() {
    register_managers(TList{});
  }
  
  /**
   * @brief Registers a manager for this SceneFactory instance.
   * @note Asserts that the manager's TYPE_ID must be unique.
   */
  template <typename T>
  requires std::derived_from<T, INodeManager>
  void register_manager() {
    if constexpr (std::constructible_from<T, const NodeSystemContext&>) {
      register_manager_factory(T::TYPE_ID,
                               [this]() -> std::unique_ptr<INodeManager> { return std::make_unique<T>(*context); });
    } else if constexpr (std::default_initializable<T>) {
      register_manager_factory(T::TYPE_ID, []() -> std::unique_ptr<INodeManager> { return std::make_unique<T>(); });
    }
  }

  void register_manager_factory(std::string_view name, ManagerFactory factory);

  /**
   * @brief Creates a SceneFactory instance.
   */
  static Result<std::unique_ptr<SceneFactory>> create(const NodeSystemContext& context);

private:
  explicit SceneFactory(const NodeSystemContext& context);

  struct NodeDefinition {
    std::vector<std::string> managers;
  };

  struct SceneDefinition {
    std::vector<std::string> managers;
    std::vector<std::string> allowed_nodes;
  };

  std::unordered_map<std::string, ManagerFactory> manager_registry;
  std::unordered_map<std::string, NodeDefinition> node_definitions;
  std::unordered_map<std::string, SceneDefinition> scene_definitions;

  const NodeSystemContext* context;
  AssetManager* asset_manager;
  MaterialPool* material_pool;
  IFileSystem* file_system;
  Logger* logger;
  ManagerReflectorBinderFactory<EngineManagers>* manager_reflector_binder_factory;
};

} // mole
