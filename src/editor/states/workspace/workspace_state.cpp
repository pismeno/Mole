#include "editor/states/workspace/workspace_state.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/im_gui_workspace_modals.hpp"
#include "editor/states/workspace/ieditor_tab.hpp"
#include "editor/states/workspace/material_document.hpp"
#include "editor/states/workspace/material_session.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/ieditor_panel.hpp"
#include "editor/states/workspace/panels/asset_browser_panel.hpp"
#include "editor/states/workspace/panels/logs_panel.hpp"
#include "editor/process_orchestrator.hpp"
#include "editor/project.hpp"
#include "editor/states/workspace/project_asset_pipeline.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/states/workspace/scene_session.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene_factory.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/resources_context.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

Result<void> render_tab(IEditorTab& tab, std::string_view name) {
  MOLE_TRY(tab.render(0), "{} tab", name);
  return mole::ok();
}

} // anonymous

WorkspaceState::WorkspaceState(const EditorContext& context) :
  context(&context),
  asset_manager(context.resources_context->asset_manager),
  material_pool(context.resources_context->material_pool),
  logger(context.os_context->logger) {}

WorkspaceState::~WorkspaceState() {
  // First: its destructor waits for running cooks, whose callbacks ask this state (is_material_open) about the sessions,
  // which are destroyed before it otherwise
  project_asset_pipeline.reset();
}

const Project& WorkspaceState::get_project() const { return *project; }

const ProjectAssets& WorkspaceState::get_project_assets() const { return *project_assets; }

Result<std::unique_ptr<WorkspaceState>> WorkspaceState::create(std::unique_ptr<Project> project, const EditorContext& context) {
  std::unique_ptr<WorkspaceState> state(new WorkspaceState(context));

  state->project = std::move(project);
  state->project_assets = std::make_unique<ProjectAssets>(context);
  state->command_timeline = std::make_unique<CommandTimeline>();
  state->asset_history = std::make_unique<CommandHistory>(state->command_timeline.get());
  state->workspace_modals = std::make_unique<ImGuiWorkspaceModals>(state->project_assets.get(), state->asset_history.get());

  IFileSystem* file_system = context.os_context->file_system;

  std::filesystem::path project_location = state->project->get_location();
  file_system->mount("project", project_location);
  file_system->mount("assets", project_location / "cache");

  // Left over from a previous session that didn't close cleanly; nothing can restore it anymore. Before the sync below,
  // which would otherwise treat the trashed .asset files as stale
  MOLE_TRY(state->project_assets->clear_trash());

  MOLE_TRY_ASSIGN(state->project_asset_pipeline, ProjectAssetPipeline::create(context, state->project.get(), state->project_assets.get(), state.get()));

  MOLE_TRY_ASSIGN(std::filesystem::path python_path, file_system->resolve("exe://python/python.exe"), "python interpreter");
  MOLE_TRY_ASSIGN(std::filesystem::path sync_script, file_system->resolve("exe://tools/sync_assets.py"), "sync_assets.py");

  MOLE_TRY(context.process_orchestrator->spawn({python_path.generic_string(), sync_script.generic_string(), (project_location / "assets").generic_string(), (project_location / "cache").generic_string()}), "spawn sync_assets.py");

  context.process_orchestrator->flush_and_wait(); // wait for asset sync before continuing
  MOLE_TRY(state->project_assets->rebuild_asset_tree());

  // The definitions live in the project root (next to mole_project.json), outside the asset pipeline.
  MOLE_TRY_ASSIGN(std::vector<uint8_t> scene_defs, file_system->read_bytes("project://scene_definitions.json"), "scene definitions");
  MOLE_TRY_ASSIGN(std::vector<uint8_t> node_defs, file_system->read_bytes("project://node_definitions.json"), "node definitions");

  const std::string_view scene_defs_text(reinterpret_cast<const char*>(scene_defs.data()), scene_defs.size());
  const std::string_view node_defs_text(reinterpret_cast<const char*>(node_defs.data()), node_defs.size());
  MOLE_TRY(context.node_system_context->scene_factory->load_scene_definitions_from(scene_defs_text), "scene definitions {}", "project://scene_definitions.json");
  MOLE_TRY(context.node_system_context->scene_factory->load_node_definitions_from(node_defs_text), "node definitions {}", "project://node_definitions.json");

  MOLE_TRY_ASSIGN(state->scene_session, state->create_scene_session(state->project->get_bootstrap_scene_asset_path()));
  MOLE_TRY(state->create_panels());

  return std::move(state);
}

Result<void> WorkspaceState::create_panels() {
  panels.push_back(std::make_unique<AssetBrowserPanel>(*context, project_assets.get(), asset_history.get(), workspace_modals.get(), this));
  panels.push_back(std::make_unique<LogsPanel>(*context));

  return mole::ok();
}

Result<std::unique_ptr<SceneSession>> WorkspaceState::create_scene_session(std::string_view path) {
  MOLE_TRY_ASSIGN(std::unique_ptr<SceneSession> session, SceneSession::create(*context, project_assets.get(), command_timeline.get(), asset_history.get(), std::string(path)), "scene {}", path);

  return std::move(session);
}

void WorkspaceState::request_scene_load(std::string path) {
  pending_scene_path = std::move(path);
}

void WorkspaceState::apply_pending_scene_load() {
  if (!pending_scene_path) return;
  std::string path = std::move(*pending_scene_path);
  pending_scene_path.reset();

  // Reopening the open scene would instantiate it from the possibly stale cooked asset, and its first auto-save would
  // overwrite newer edits
  if (scene_session && scene_session->get_relative_asset_path() == path) return;

  auto r_session = create_scene_session(path);
  if (!r_session) {
    logger->error(r_session.failure(), "Failed to load scene {}, keeping the current one", path);
    return;
  }
  if (scene_session) {
    scene_session->save_if_changed();
  }
  scene_session = std::move(r_session).value();
}

void WorkspaceState::request_material_open(std::string path) {
  pending_material_path = std::move(path);
}

bool WorkspaceState::is_material_open(UUID uuid) const {
  return material_session && material_session->get_document().get_uuid() == uuid;
}

void WorkspaceState::apply_pending_material_open() {
  if (!pending_material_path) return;
  std::string path = std::move(*pending_material_path);
  pending_material_path.reset();

  if (material_session && material_session->get_document().get_relative_asset_path() == path) return;

  // Created before the old one goes, so a failed open keeps the current tab
  auto r_session = MaterialSession::create(*context, project_assets.get(), command_timeline.get(), path);
  if (!r_session) {
    logger->error(r_session.failure(), "Failed to open material {}", path);
    return;
  }
  if (material_session) {
    material_session->save_if_changed();
  }
  material_session = std::move(r_session).value();
}

void WorkspaceState::update_material_session() {
  if (!material_session) return;

  if (material_session->is_close_requested()) {
    material_session->save_if_changed();
    material_session.reset();
    return;
  }
  auto r_material = material_session->update();
  if (!r_material) {
    logger->error(r_material.failure(), "Failed to update material {}", material_session->get_document().get_relative_asset_path());
  }
}

IEditorTab* WorkspaceState::get_shortcut_tab() const {
  // Only one tab gets them, so Ctrl+Z isn't queued twice
  if (material_session && material_session->is_selected()) return material_session.get();
  return scene_session.get();
}

void WorkspaceState::update() {
  apply_pending_scene_load();
  apply_pending_material_open();
  project_asset_pipeline->update();
  auto r_scene = scene_session->update();
  if (!r_scene) {
    logger->error(r_scene.failure(), "Failed to update scene {}", scene_session->get_relative_asset_path());
  }
  update_material_session();
}

void WorkspaceState::end_frame() {
  scene_session->end_frame();
  if (material_session) {
    material_session->end_frame();
  }
  material_pool->sweep(600);
}

std::unique_ptr<IEditorState> WorkspaceState::take_next_state() { return nullptr; }

Result<void> WorkspaceState::render() {
  auto dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

  // Shortcuts only queue actions; they run between frames, so the panels below still draw the scene unchanged
  auto r_shortcuts = get_shortcut_tab()->handle_shortcuts();
  if (!r_shortcuts) {
    logger->error(r_shortcuts.failure(), "Failed to queue a shortcut action");
  }

  auto r_tabs = render_editor_tabs();
  if (!r_tabs) {
    logger->error(r_tabs.failure(), "Failed to render editor tabs");
  }
  render_panels(panels, dockspace_id);

  auto r_scene_modals = scene_session->render_modals();
  if (!r_scene_modals) {
    logger->error(r_scene_modals.failure(), "Failed to render scene modals");
  }

  if (material_session) {
    auto r_material_modals = material_session->render_modals();
    if (!r_material_modals) {
      logger->error(r_material_modals.failure(), "Failed to render material modals");
    }
  }

  // Must come last: confirming the rename modal rebuilds the asset tree right away, and nothing later in the frame reads it
  auto r_workspace_modals = workspace_modals->render();
  if (!r_workspace_modals) {
    logger->error(r_workspace_modals.failure(), "Failed to render workspace modals");
  }

  return mole::ok();
}

Result<void> WorkspaceState::render_editor_tabs() {
  ImGuiWindowClass host_class;
  // The tab bar inside replaces the dock tab. Nothing may dock over the host: a window tabbed next to it would hide the
  // host, and with it every editor tab
  host_class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_AutoHideTabBar | ImGuiDockNodeFlags_NoDockingOverMe;
  ImGui::SetNextWindowClass(&host_class);

  std::optional<ImGuiPanelScope> host;
  {
    // Popped right after Begin: the panels rendered inside the host are windows too and must keep the normal padding
    ImGuiStyleVarScope padding{ImGuiStyleVar_WindowPadding, 0.0f, 0.0f};
    host.emplace("Editor Tabs", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  }

  // No early return when the host or the tab bar didn't begin: a hidden host sends every tab down its keep-alive path
  ImGuiTabBarScope tab_bar{"##EditorTabs"};
  // Every tab renders even when an earlier one failed: a skipped tab would undock its panels
  FirstFailure failures;
  failures.keep(render_tab(*scene_session, "scene"));
  if (material_session) {
    failures.keep(render_tab(*material_session, "material"));
  }
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

void WorkspaceState::render_panels(std::span<const std::unique_ptr<IEditorPanel>> panels_to_render, uint32_t dockspace_id) {
  for (const auto& panel : panels_to_render) {
    auto r_render_panel = panel->render(dockspace_id);
    if (!r_render_panel) {
      logger->error(r_render_panel.failure(), "Failed to render panel");
    }
  }
}

} // mole
