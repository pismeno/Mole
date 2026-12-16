#include "editor/scene_session.hpp"

#include <memory>
#include <span>
#include <utility>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/actions/scene_actions.hpp"
#include "editor/command_history.hpp"
#include "editor/editor_context.hpp"
#include "editor/ieditor_panel.hpp"
#include "editor/node_operations.hpp"
#include "editor/panels/game_viewport_panel.hpp"
#include "editor/panels/node_inspector_panel.hpp"
#include "editor/panels/scene_hierarchy_panel.hpp"
#include "editor/project_assets.hpp"
#include "editor/scene_document.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene_factory.hpp"
#include "utils/result.hpp"

namespace mole {

SceneSession::~SceneSession() = default;

Result<std::unique_ptr<SceneSession>> SceneSession::create(const EditorContext& context, ProjectAssets* project_assets, std::string scene_asset_path) {
  std::unique_ptr<SceneSession> session(new SceneSession());
  MOLE_TRY(session->init(context, project_assets, std::move(scene_asset_path)));
  return std::move(session);
}

Result<void> SceneSession::init(const EditorContext& context, ProjectAssets* project_assets, std::string scene_asset_path) {
  const NodeSystemContext& node_system_context = *context.node_system_context;
  this->project_assets = project_assets;
  editor_context = &context;
  action_registry = context.action_registry;

  // The document owns the scene, so it comes first: everything below captures scene_context.scene
  MOLE_TRY_ASSIGN(scene_document, SceneDocument::create(context, std::move(scene_asset_path), project_assets));
  selection = std::make_unique<SceneSelection>();
  read_binder = node_system_context.manager_reflector_binder_factory->create_binder<JsonReadReflector>();
  write_binder = node_system_context.manager_reflector_binder_factory->create_binder<JsonWriteReflector>();
  command_history = std::make_unique<CommandHistory>();

  scene_context = SceneContext{
    .scene = &scene_document->get_scene(),
    .scene_document = scene_document.get(),
    .selection = selection.get(),
    .command_history = command_history.get(),
    .read_binder = read_binder.get(),
    .write_binder = write_binder.get()
  };

  node_operations = std::make_unique<NodeOperations>(scene_context);
  scene_context.node_operations = node_operations.get();

  MOLE_TRY_ASSIGN(std::unique_ptr<GameViewportPanel> game_viewport_panel, GameViewportPanel::create(context, scene_context));
  panels.push_back(std::move(game_viewport_panel));
  panels.push_back(std::make_unique<SceneHierarchyPanel>(context, scene_context, project_assets));
  panels.push_back(std::make_unique<NodeInspectorPanel>(context, scene_context));

  return mole::ok();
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

} // mole
