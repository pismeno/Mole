#pragma once

#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"

namespace mole {

class CommandHistory;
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
  /** @brief Read binder shared by the inspector and the commands it pushes, so undo entries never outlive it. */
  const ManagerReflectorBinder<JsonReadReflector>* read_binder;
};

} // mole
