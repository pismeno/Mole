#include "editor/states/workspace_state.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "editor/command_history.hpp"
#include "editor/command_timeline.hpp"
#include "editor/dialogs/im_gui_workspace_dialogs.hpp"
#include "editor/editor_context.hpp"
#include "editor/ieditor_panel.hpp"
#include "editor/panels/asset_browser_panel.hpp"
#include "editor/panels/logs_panel.hpp"
#include "editor/process_orchestrator.hpp"
#include "editor/project.hpp"
#include "editor/project_asset_pipeline.hpp"
#include "editor/project_assets.hpp"
#include "editor/scene_session.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene_factory.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"

namespace mole {

WorkspaceState::WorkspaceState(const EditorContext& context) :
  context(&context),
  asset_manager(context.resources_context->asset_manager),
  logger(context.os_context->logger) {}

WorkspaceState::~WorkspaceState() = default;

const Project& WorkspaceState::get_project() const { return *project; }

const ProjectAssets& WorkspaceState::get_project_assets() const { return *project_assets; }

Result<std::unique_ptr<WorkspaceState>> WorkspaceState::create(std::unique_ptr<Project> project, const EditorContext& context) {
  std::unique_ptr<WorkspaceState> state(new WorkspaceState(context));

  state->project = std::move(project);
  state->project_assets = std::make_unique<ProjectAssets>(context);
  state->command_timeline = std::make_unique<CommandTimeline>();
  state->asset_history = std::make_unique<CommandHistory>(state->command_timeline.get());
  state->workspace_dialogs = std::make_unique<ImGuiWorkspaceDialogs>(state->project_assets.get(), state->asset_history.get());

  IFileSystem* file_system = context.os_context->file_system;

  std::filesystem::path project_location = state->project->get_location();
  file_system->mount("project", project_location);
  file_system->mount("assets", project_location / "cache");

  // Left over from a previous session that didn't close cleanly; nothing can restore it anymore. Before the sync below,
  // which would otherwise treat the trashed .asset files as stale
  MOLE_TRY(state->project_assets->clear_trash());

  MOLE_TRY_ASSIGN(state->project_asset_pipeline, ProjectAssetPipeline::create(context, state->project.get(), state->project_assets.get()));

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
  panels.push_back(std::make_unique<AssetBrowserPanel>(*context, project_assets.get(), asset_history.get(), workspace_dialogs.get(), this));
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

  auto r_session = create_scene_session(path);
  if (!r_session) {
    logger->error(r_session.failure(), "Failed to load scene {}, keeping the current one", path);
    return;
  }
  scene_session = std::move(r_session).value();
}

void WorkspaceState::update() {
  apply_pending_scene_load();
  project_asset_pipeline->update();
  scene_session->update();
}

void WorkspaceState::end_frame() {
  scene_session->end_frame();
}

std::unique_ptr<IEditorState> WorkspaceState::take_next_state() { return nullptr; }

Result<void> WorkspaceState::render() {
  auto dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

  // TODO temporary debug keys for testing scene switching, remove once there is a UI trigger
  if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) request_scene_load("scene.scene.json");
  if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) request_scene_load("scene2.scene.json");
  if (ImGui::IsKeyPressed(ImGuiKey_F7, false)) request_scene_load("missing.scene.json"); // failure path, keeps the current scene

  // Shortcuts only queue actions; they run between frames, so the panels below still draw the scene unchanged
  auto r_shortcuts = scene_session->handle_shortcuts();
  if (!r_shortcuts) {
    logger->error(r_shortcuts.failure(), "Failed to queue a shortcut action");
  }

  render_panels(scene_session->get_panels(), dockspace_id);
  render_panels(panels, dockspace_id);

  // Must come last: confirming the rename dialog rebuilds the asset tree right away, and nothing later in the frame reads it
  auto r_dialogs = workspace_dialogs->render();
  if (!r_dialogs) {
    logger->error(r_dialogs.failure(), "Failed to render workspace dialogs");
  }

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
