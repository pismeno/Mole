#include "editor/states/workspace/scene_session.hpp"

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/ieditor_panel.hpp"
#include "editor/states/workspace/im_gui_scene_modals.hpp"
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
#include "node_system/material_gatherer.hpp"
#include "resources/resources_context.hpp"
#include "resources/material_pool.hpp"
#include "osal/os_context.hpp"
#include "osal/logger.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

namespace mole {

SceneSession::~SceneSession() = default;

SceneSession::SceneSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, CommandHistory* asset_history) :
  project_assets(project_assets),
  command_timeline(command_timeline),
  asset_history(asset_history),
  editor_context(&context),
  action_registry(context.action_registry),
  material_gatherer(context.node_system_context->material_gatherer),
  material_pool(context.resources_context->material_pool),
  logger(context.os_context->logger) {}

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
    .selection = session->selection.get(),
    .command_history = session->command_history.get(),
    .read_binder = session->read_binder.get(),
    .write_binder = session->write_binder.get()
  };

  session->node_operations = std::make_unique<NodeOperations>(scene_context);
  scene_context.node_operations = session->node_operations.get();
  // Before the panels: they copy scene_context
  session->scene_modals = std::make_unique<ImGuiSceneModals>(scene_context);
  scene_context.scene_modals = session->scene_modals.get();

  MOLE_TRY_ASSIGN(std::unique_ptr<GameViewportPanel> game_viewport_panel, GameViewportPanel::create(context, scene_context));
  session->panels.push_back(std::move(game_viewport_panel));
  session->panels.push_back(std::make_unique<SceneHierarchyPanel>(context, scene_context, project_assets));
  session->panels.push_back(std::make_unique<NodeInspectorPanel>(context, scene_context));

  return std::move(session);
}

Result<void> SceneSession::update() {
  scene_document->get_scene().update();
  auto r_material_ids = material_gatherer->gather_material_ids(scene_document->get_scene());
  // On failure nothing is marked this frame. Harmless today: the gather only fails when the scene type has no drawable
  // manager, so no drawables hold materials. If it ever gains a transient failure, repeated failures would let
  // MaterialPool::sweep destroy materials that are still in use.
  if (r_material_ids) {
    material_pool->mark(r_material_ids.value());
  }
  // No IsAnyItemActive gate: live previews (inspector drags) don't push commands, so they don't change the stamp.
  // Runs even when the gather failed, so a gather failure never blocks auto-save.
  save_if_changed();
  MOLE_TRY(std::move(r_material_ids), "scene {}", get_relative_asset_path());
  return mole::ok();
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

  return mole::ok();
}

Result<void> SceneSession::render(uint32_t /*dockspace_id*/) {
  // Independent of the ID stack: BeginTabBar pushes its ID, and the keep-alive path may run without the tab bar
  const ImGuiID tab_dockspace_id = ImHashStr("SceneTabDockspace");
  const std::string label = std::format("{}###SceneTab", scene_document->get_relative_asset_path());

  // The tab's dockspace and its panels share a class that refuses unclassed windows: scene panels dock only inside
  // this tab (or float), and the shared panels (Asset Browser, Logs) can't dock into it
  ImGuiWindowClass panel_class;
  panel_class.ClassId = tab_dockspace_id;
  panel_class.DockingAllowUnclassed = false;

  ImGuiTabItemScope tab{label.c_str()};
  selected = static_cast<bool>(tab);
  if (!tab) {
    // Hidden tab or hidden host window: windows docked into an unsubmitted dockspace would undock. The class is passed
    // here too because DockSpace overwrites the node's class on every call
    ImGui::DockSpace(tab_dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_KeepAliveOnly, &panel_class);
    return mole::ok();
  }

  // The split layout comes from d_imgui.ini
  ImGui::DockSpace(tab_dockspace_id, ImVec2(0.0f, 0.0f), 0, &panel_class);

  // Panel failures are rare and user-triggered: keep the first, WorkspaceState logs it
  FirstFailure failures;
  for (const auto& panel : panels) {
    // Applies to the panel's own window: every scene panel begins its window before any other window
    ImGui::SetNextWindowClass(&panel_class);
    failures.keep(panel->render(tab_dockspace_id));
  }
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

bool SceneSession::is_selected() const {
  return selected;
}

Result<void> SceneSession::render_modals() {
  MOLE_TRY(scene_modals->render());
  return mole::ok();
}

std::string_view SceneSession::get_relative_asset_path() const {
  return scene_document->get_relative_asset_path();
}

void SceneSession::save_if_changed() {
  const uint64_t stamp = command_history->get_undo_stamp();
  if (stamp == saved_stamp) return;

  // Set even on failure: retried on the next edit, not every frame
  saved_stamp = stamp;
  auto r_save = scene_document->save();
  if (!r_save) {
    logger->error(r_save.failure(), "Auto-save of scene {} failed", scene_document->get_relative_asset_path());
  }
}

} // mole