#pragma once

#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"

namespace mole {

class CommandHistory;
class NodeOperations;
class Scene;
class SceneSelection;

template <CReflector TReflector>
class ManagerReflectorBinder;

/**
 * @brief Non-owning view of everything tied to the open scene, owned by SceneSession and handed to scene panels.
 */
struct SceneContext {
  Scene* scene;
  SceneSelection* selection;
  CommandHistory* command_history;
  /** @brief JSON binders shared by panels and the commands they push, so undo entries never outlive them. */
  const ManagerReflectorBinder<JsonReadReflector>* read_binder;
  const ManagerReflectorBinder<JsonWriteReflector>* write_binder;
  /** @brief The only place scene panels and shortcuts mutate nodes (undoable, keeps the selection consistent). */
  NodeOperations* node_operations;
};

} // mole
