#include "editor/states/workspace/scene_session.hpp"

#include <memory>
#include <span>
#include <utility>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/actions/scene_actions.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/editor_context.hpp"
#include "editor/states/workspace/ieditor_panel.hpp"
#include "editor/states/workspace/im_gui_scene_dialogs.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/panels/game_viewport_panel.hpp"
#include "editor/states/workspace/panels/node_inspector_panel.hpp"
#include "editor/states/workspace/panels/scene_hierarchy_panel.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/states/workspace/scene_document.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene_factory.hpp"
#include "utils/result.hpp"

namespace mole {

SceneSession::~SceneSession() = default;

SceneSession::SceneSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history) :
  project_assets(project_assets),
  command_timeline(command_timeline),
  asset_history(asset_history),
  editor_context(&context),
  action_registry(context.action_registry) {}

Result<std::unique_ptr<SceneSession>> SceneSession::create(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history, std::string scene_asset_path) {
  std::unique_ptr<SceneSession> session(new SceneSession(context, project_assets, command_timeline, asset_history));
  const NodeSystemContext& node_system_context = *context.node_system_context;

  // The document owns the scene, so it comes first: everything below captures scene_context.scene
  MOLE_TRY_ASSIGN(session->scene_document, SceneDocument::create(context, std::move(scene_asset_path), project_assets));
  session->selection = std::make_unique<SceneSelection>();
  session->read_binder = node_system_context.manager_reflector_binder_factory->create_binder<JsonReadReflector>();
  session->write_binder = node_system_context.manager_reflector_binder_factory->create_binder<JsonWriteReflector>();
  session->command_history = std::make_unique<CommandHistory>(command_timeline);

  SceneContext& scene_context = session->scene_context;
  scene_context = SceneContext{
    .scene = &session->scene_document->get_scene(),
    .scene_document = session->scene_document.get(),
    .selection = session->selection.get(),
    .command_history = session->command_history.get(),
    .read_binder = session->read_binder.get(),
    .write_binder = session->write_binder.get()
  };

  session->node_operations = std::make_unique<NodeOperations>(scene_context);
  scene_context.node_operations = session->node_operations.get();
  // Before the panels: they copy scene_context
  session->scene_dialogs = std::make_unique<ImGuiSceneDialogs>(scene_context);
  scene_context.scene_dialogs = session->scene_dialogs.get();

  MOLE_TRY_ASSIGN(std::unique_ptr<GameViewportPanel> game_viewport_panel, GameViewportPanel::create(context, scene_context));
  session->panels.push_back(std::move(game_viewport_panel));
  session->panels.push_back(std::make_unique<SceneHierarchyPanel>(context, scene_context, project_assets));
  session->panels.push_back(std::make_unique<NodeInspectorPanel>(context, scene_context));

  return std::move(session);
}

void SceneSession::update() {
  scene_document->get_scene().update();
}

void SceneSession::end_frame() {
  scene_document->get_scene().end_frame();
}

Result<void> SceneSession::handle_shortcuts() {
  // Undoing mid-drag would fight the widget's live preview and its pending undo snapshot
  if (ImGui::IsAnyItemActive()) return mole::ok();

  ActionContext action_context{
    .editor_context = *editor_context,
    .project_assets = project_assets,
    .scene_context = &scene_context,
    .command_timeline = command_timeline,
    .asset_history = asset_history,
    .node = selection->get_selected()
  };

  // A disabled action (nothing to undo, no valid selection) is a no-op in queue_action
  const ImGuiInputFlags flags = ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_Repeat;
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, flags)) {
    MOLE_TRY(action_registry->queue_action(EDIT_UNDO, action_context), "Ctrl+Z shortcut");
  }
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, flags)) {
    MOLE_TRY(action_registry->queue_action(EDIT_REDO, action_context), "Ctrl+Y shortcut");
  }
  if (ImGui::Shortcut(ImGuiKey_Delete, ImGuiInputFlags_RouteGlobal)) {
    MOLE_TRY(action_registry->queue_action(NODE_DELETE, action_context), "Delete shortcut");
  }
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, flags)) {
    MOLE_TRY(action_registry->queue_action(SCENE_SAVE, action_context), "Save shortcut");
  }

  return mole::ok();
}

std::span<const std::unique_ptr<IEditorPanel>> SceneSession::get_panels() const {
  return panels;
}

Result<void> SceneSession::render_dialogs() {
  MOLE_TRY(scene_dialogs->render());
  return mole::ok();
}

} // mole
