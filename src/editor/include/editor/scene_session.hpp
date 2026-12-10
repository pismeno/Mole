#pragma once

#include <memory>
#include <span>
#include <vector>

#include "editor/scene_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
class CommandHistory;
class IEditorPanel;
class NodeOperations;
class Scene;
class SceneSelection;
struct EditorContext;

/**
 * @brief Everything tied to one open scene (scene, selection, undo history, scene panels), created and replaced as a unit.
 */
class SceneSession {
public:
  /** @brief Instantiates the scene and creates its selection, history and panels. */
  static Result<std::unique_ptr<SceneSession>> create(const EditorContext& context, AssetHandle<SceneAsset> scene_asset);
  ~SceneSession();

  void update();
  void end_frame();

  /**
   * @brief Runs the undo (Ctrl+Z), redo (Ctrl+Y) and delete-selected-node (Delete) actions through the ActionRegistry.
   * Call inside an ImGui frame, before the scene panels render. A focused text field keeps the shortcuts for itself.
   */
  Result<void> handle_shortcuts();

  /** @brief Panels that show or edit this scene, destroyed together with it. */
  [[nodiscard]] std::span<const std::unique_ptr<IEditorPanel>> get_panels() const;

private:
  SceneSession() = default;

  Result<void> init(const EditorContext& context, AssetHandle<SceneAsset> scene_asset);

  // Declaration order is destruction order in reverse: panels go first, the scene last.
  std::unique_ptr<Scene> scene;
  std::unique_ptr<SceneSelection> selection;
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder;
  std::unique_ptr<ManagerReflectorBinder<JsonWriteReflector>> write_binder;
  std::unique_ptr<CommandHistory> command_history;
  std::unique_ptr<NodeOperations> node_operations;
  SceneContext scene_context{};
  std::vector<std::unique_ptr<IEditorPanel>> panels;

  ActionRegistry* action_registry;
};

} // mole
