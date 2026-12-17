#pragma once

#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"

namespace mole {

class CommandHistory;
class ISceneDialogs;
class NodeOperations;
class Scene;
class SceneDocument;
class SceneSelection;

template <CReflector TReflector>
class ManagerReflectorBinder;

/**
 * @brief Non-owning view of everything tied to the open scene, owned by SceneSession and handed to scene panels.
 */
struct SceneContext {
  /** @brief The document's scene, kept as a direct pointer so scene-only code (NodeOperations, commands) doesn't depend on SceneDocument. */
  Scene* scene;
  SceneDocument* scene_document;
  SceneSelection* selection;
  CommandHistory* command_history;
  NodeOperations* node_operations;
  /** @brief Modal dialogs of this scene; how scene actions ask for user input. */
  ISceneDialogs* scene_dialogs;

  ManagerReflectorBinder<JsonReadReflector>* read_binder;
  ManagerReflectorBinder<JsonWriteReflector>* write_binder;
};

} // mole
