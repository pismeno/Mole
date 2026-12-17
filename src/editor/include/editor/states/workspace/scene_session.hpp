#pragma once

#include <memory>
#include <span>
#include <vector>

#include "editor/states/workspace/scene_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class ProjectAssets;
class ActionRegistry;
class CommandHistory;
class CommandTimeline;
class IEditorPanel;
class ImGuiSceneDialogs;
class NodeOperations;
class SceneDocument;
class SceneSelection;
struct EditorContext;

/**
 * @brief Everything tied to one open scene (scene, selection, undo history, scene panels), created and replaced as a unit.
 */
class SceneSession {
public:
  /** @brief Instantiates the scene and creates its selection, panels and history (registered with command_timeline). */
  static Result<std::unique_ptr<SceneSession>> create(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history, std::string scene_asset_path);
  ~SceneSession();

  void update();
  void end_frame();

  /**
   * @brief Runs the undo (Ctrl+Z), redo (Ctrl+Y) and delete-selected-node (Delete) actions through the ActionRegistry.
   * Undo and redo follow the CommandTimeline, so they act on the most recent edit of the scene or the assets.
   * Call inside an ImGui frame, before the scene panels render. A focused text field keeps the shortcuts for itself.
   */
  Result<void> handle_shortcuts();

  /** @brief Panels that show or edit this scene, destroyed together with it. */
  [[nodiscard]] std::span<const std::unique_ptr<IEditorPanel>> get_panels() const;

  /** @brief Draws this scene's modal dialogs; call once per frame after all panels. */
  Result<void> render_dialogs();

private:
  explicit SceneSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history);

  // Declaration order is destruction order in reverse: panels go first, the document (and its scene) last.
  std::unique_ptr<SceneDocument> scene_document;
  std::unique_ptr<SceneSelection> selection;
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder;
  std::unique_ptr<ManagerReflectorBinder<JsonWriteReflector>> write_binder;
  std::unique_ptr<CommandHistory> command_history;
  std::unique_ptr<NodeOperations> node_operations;
  std::unique_ptr<ImGuiSceneDialogs> scene_dialogs;
  SceneContext scene_context{};
  std::vector<std::unique_ptr<IEditorPanel>> panels;

  ProjectAssets* project_assets;
  CommandTimeline* command_timeline;
  CommandHistory* asset_history;

  const EditorContext* editor_context;
  ActionRegistry* action_registry;
};

} // mole
