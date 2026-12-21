#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "editor/states/workspace/ieditor_tab.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class ProjectAssets;
class ActionRegistry;
class CommandHistory;
class CommandTimeline;
class ImGuiSceneModals;
class NodeOperations;
class SceneDocument;
class SceneSelection;
struct EditorContext;
class MaterialGatherer;
class MaterialPool;
class Logger;

/**
 * @brief Everything tied to one open scene (scene, selection, undo history, scene panels), created and replaced as a unit.
 */
class SceneSession : public IEditorTab {
public:
  /** @brief Instantiates the scene and creates its selection, panels and history (registered with command_timeline). */
  static Result<std::unique_ptr<SceneSession>> create(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history, std::string scene_asset_path);
  ~SceneSession();

  Result<void> update() override;
  void end_frame() override;

  /**
   * @brief Runs the undo (Ctrl+Z), redo (Ctrl+Y) and delete-selected-node (Delete) actions through the ActionRegistry.
   * Undo and redo follow the CommandTimeline, so they act on the most recent edit of the scene or the assets.
   * Call inside an ImGui frame, before the scene panels render. A focused text field keeps the shortcuts for itself.
   */
  Result<void> handle_shortcuts() override;

  /**
   * @brief Draws the scene tab item. When the tab is shown, submits the tab's own dockspace and renders the scene panels
   * into it; otherwise only keeps that dockspace alive. dockspace_id (the host's) is unused.
   */
  Result<void> render(uint32_t dockspace_id) override;

  /** @brief Draws this scene's modals; call once per frame after all panels. */
  Result<void> render_modals() override;

  [[nodiscard]] bool is_selected() const override;

  /**
   * @brief Saves the scene when its undo state changed since the last save (the top undo stamp differs). Called every
   * frame by update(), and by WorkspaceState before replacing the session. A failed save is logged and retried on the
   * next edit.
   */
  void save_if_changed();

  /** @brief The open scene's path relative to 'project://assets/'. */
  [[nodiscard]] std::string_view get_relative_asset_path() const;

private:
  explicit SceneSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history);

  std::unique_ptr<SceneDocument> scene_document;
  std::unique_ptr<SceneSelection> selection;
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder;
  std::unique_ptr<ManagerReflectorBinder<JsonWriteReflector>> write_binder;
  std::unique_ptr<CommandHistory> command_history;
  std::unique_ptr<NodeOperations> node_operations;
  std::unique_ptr<ImGuiSceneModals> scene_modals;
  SceneContext scene_context{};
  std::vector<std::unique_ptr<IEditorPanel>> panels;
  bool selected = false;
  /** @brief Undo-top stamp at the last save; 0 = the empty stack at open, so opening isn't an edit. */
  uint64_t saved_stamp = 0;

  ProjectAssets* project_assets;
  CommandTimeline* command_timeline;
  CommandHistory* asset_history;

  const EditorContext* editor_context;
  ActionRegistry* action_registry;
  MaterialGatherer* material_gatherer;
  MaterialPool* material_pool;
  Logger* logger;
};

} // mole
