#pragma once

#include "editor/icommand.hpp"

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "node_system/manager_reflector_binder.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Scene;

/**
 * @brief Undoable destruction of a node and its subtree. Execute snapshots the subtree (types, parents, manager data)
 * before destroying it; undo recreates every node with its original UUID, so other commands referring to them keep working.
 * @note Undo appends the restored node as the last child of its parent, so the sibling order is not restored.
 */
class DestroyNodeCommand : public ICommand {
public:
  using ReadBinder = ManagerReflectorBinder<JsonReadReflector>;
  using WriteBinder = ManagerReflectorBinder<JsonWriteReflector>;

  explicit DestroyNodeCommand(Scene* scene, const ReadBinder* read_binder, const WriteBinder* write_binder, UUID node_uuid);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  struct NodeSnapshot {
    UUID uuid;
    /** @brief Nil for a root node. */
    UUID parent_uuid;
    std::string type;
    /** @brief Manager data keyed by manager TYPE_ID, in the JsonWriteReflector layout. */
    nlohmann::json managers;
  };

  Result<void> snapshot_subtree(NodeID root_id);

  Scene* scene;
  const ReadBinder* read_binder;
  const WriteBinder* write_binder;
  UUID node_uuid;
  /** @brief Subtree in pre-order, so every parent comes before its children. */
  std::vector<NodeSnapshot> snapshots;
};

} // mole
