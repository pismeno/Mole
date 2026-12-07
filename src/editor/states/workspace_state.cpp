#include "editor/states/workspace_state.hpp"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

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
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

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

  IFileSystem* file_system = context.os_context->file_system;

  std::filesystem::path project_location = state->project->get_location();
  file_system->mount("project", project_location);
  file_system->mount("assets", project_location / "cache");

  MOLE_TRY_ASSIGN(state->project_asset_pipeline, ProjectAssetPipeline::create(context, state->project.get(), state->project_assets.get()));

  MOLE_TRY_ASSIGN(std::filesystem::path python_path, file_system->resolve("exe://python/python.exe"), "python interpreter");
  MOLE_TRY_ASSIGN(std::filesystem::path sync_script, file_system->resolve("exe://tools/sync_assets.py"), "sync_assets.py");

  MOLE_TRY(context.process_orchestrator->spawn({python_path.generic_string(), sync_script.generic_string(), (project_location / "assets").generic_string(), (project_location / "cache").generic_string()}), "spawn sync_assets.py");

  context.process_orchestrator->flush_and_wait(); // wait for asset sync before continuing
  MOLE_TRY(state->project_assets->rebuild_asset_tree());

  MOLE_TRY_ASSIGN(UUID scene_defs_uuid, state->project_assets->resolve("scene_definitions.json", EAssetType::Text)); // TODO remove ties to workspace/project
  MOLE_TRY_ASSIGN(AssetHandle<TextAsset> scene_defs, state->asset_manager->acquire<TextAsset>(scene_defs_uuid), "scene definitions {}", "scene_definitions.json");

  MOLE_TRY_ASSIGN(UUID node_defs_uuid, state->project_assets->resolve("node_definitions.json", EAssetType::Text)); // TODO remove ties to workspace/project
  MOLE_TRY_ASSIGN(AssetHandle<TextAsset> node_defs, state->asset_manager->acquire<TextAsset>(node_defs_uuid), "node definitions {}", "node_definitions.json");

  MOLE_TRY(context.node_system_context->scene_factory->load_scene_definitions_from(scene_defs->as_string_view()), "scene definitions {}", "scene_definitions.json");
  MOLE_TRY(context.node_system_context->scene_factory->load_node_definitions_from(node_defs->as_string_view()), "node definitions {}", "node_definitions.json");

  MOLE_TRY_ASSIGN(state->scene_session, state->create_scene_session("scene.scene.json")); // TODO get current scene from some project_manifest.json
  MOLE_TRY(state->create_panels());

  return std::move(state);
}

Result<void> WorkspaceState::create_panels() {
  panels.push_back(std::make_unique<AssetBrowserPanel>(project_assets.get()));
  panels.push_back(std::make_unique<LogsPanel>(*context));

  return mole::ok();
}

Result<std::unique_ptr<SceneSession>> WorkspaceState::create_scene_session(std::string_view path) {
  MOLE_TRY_ASSIGN(UUID scene_asset_uuid, project_assets->resolve(path, EAssetType::Scene));
  MOLE_TRY_ASSIGN(AssetHandle<SceneAsset> scene_asset, asset_manager->acquire<SceneAsset>(scene_asset_uuid), "scene {}", path);
  MOLE_TRY_ASSIGN(std::unique_ptr<SceneSession> session, SceneSession::create(*context, std::move(scene_asset)), "scene {}", path);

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

Result<void> WorkspaceState::render() {
  auto dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

  // TODO temporary debug keys for testing scene switching, remove once there is a UI trigger
  if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) request_scene_load("scene.scene.json");
  if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) request_scene_load("scene2.scene.json");
  if (ImGui::IsKeyPressed(ImGuiKey_F7, false)) request_scene_load("missing.scene.json"); // failure path, keeps the current scene

  // Before the panels, so every panel draws the scene as it is after the undo/redo
  auto r_shortcuts = scene_session->handle_shortcuts();
  if (!r_shortcuts) {
    logger->error(r_shortcuts.failure(), "Failed to apply undo/redo");
  }

  render_panels(scene_session->get_panels(), dockspace_id);
  render_panels(panels, dockspace_id);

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
