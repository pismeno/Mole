#pragma once

#include <string>
#include <string_view>

#include "node_system/node_types.hpp"
#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandHistory;
class Scene;
class SceneSelection;
struct SceneContext;

template <CReflector TReflector>
class ManagerReflectorBinder;

/**
 * @brief Undoable node actions of one open scene; every UI trigger (menus, shortcuts) goes through it.
 * Each action pushes a command onto the scene's history and keeps the selection consistent.
 */
class NodeOperations {
public:
  explicit NodeOperations(const SceneContext& scene_context);

  /** @brief Creates a node under parent_id (NodeID::INVALID = scene root), selects it, returns its NodeID. */
  Result<NodeID> create_child(NodeID parent_id, std::string_view node_type);

  /** @brief Destroys the node and its subtree; clears the selection if it was inside the subtree. */
  Result<void> destroy(NodeID node_id);

  /** @brief Whether node_id may move under new_parent_id (NodeID::INVALID = scene root): not itself, a descendant or its current parent. */
  [[nodiscard]] bool can_reparent(NodeID node_id, NodeID new_parent_id) const;

  /** @brief Moves the node (with its subtree) under new_parent_id (NodeID::INVALID = scene root). */
  Result<void> reparent(NodeID node_id, NodeID new_parent_id);

  /** @brief Sets the node's NameManager name; an unchanged name pushes nothing. Fails if the node has no name. */
  Result<void> rename(NodeID node_id, std::string new_name);

private:
  Scene* scene;
  SceneSelection* selection;
  ManagerReflectorBinder<JsonReadReflector>* read_binder;
  ManagerReflectorBinder<JsonWriteReflector>* write_binder;

  CommandHistory* command_history;
};

} // mole
