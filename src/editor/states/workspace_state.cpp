#ifndef NOMINMAX
#define NOMINMAX
#include "editor/panels/asset_browser_panel.hpp"
#include "editor/panels/logs_panel.hpp"
#endif

#include "editor/states/workspace_state.hpp"

#include <cassert>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include <imgui.h>

#include "editor/command_history.hpp"
#include "editor/editor_context.hpp"
#include "editor/file_watcher.hpp"
#include "editor/iim_gui_bridge.hpp"
#include "editor/process_orchestrator.hpp"
#include "editor/project.hpp"
#include "editor/project_asset_pipeline.hpp"
#include "editor/project_assets.hpp"
#include "editor/panels/game_viewport_panel.hpp"
#include "editor/panels/scene_hierarchy_panel.hpp"
#include "editor/panels/node_inspector_panel.hpp"
#include "editor/panels/asset_browser_panel.hpp"
#include "editor/panels/logs_panel.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene.hpp"
#include "node_system/scene_factory.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

WorkspaceState::WorkspaceState(const EditorContext& context) : 
  asset_manager(context.resources_context->asset_manager),
  logger(context.os_context->logger),
  scene_factory(context.node_system_context->scene_factory) {}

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

  MOLE_TRY(state->scene_factory->load_scene_definitions_from(scene_defs->as_string_view()), "scene definitions {}", "scene_definitions.json");
  MOLE_TRY(state->scene_factory->load_node_definitions_from(node_defs->as_string_view()), "node definitions {}", "node_definitions.json");

  MOLE_TRY(state->load_scene("scene.scene.json")); // TODO get current scene from some project_manifest.json

  state->scene_selection = std::make_unique<SceneSelection>();
  state->command_history = std::make_unique<CommandHistory>();
  
  MOLE_TRY(state->create_panels(context));

  return std::move(state);
}

Result<void> WorkspaceState::create_panels(const EditorContext& context) {
  MOLE_TRY_ASSIGN(std::unique_ptr<GameViewportPanel> game_viewport_panel, GameViewportPanel::create(context, scene.get()));
  panels.push_back(std::move(game_viewport_panel));
  panels.push_back(std::make_unique<SceneHierarchyPanel>(scene.get(), scene_selection.get()));
  panels.push_back(std::make_unique<NodeInspectorPanel>(context, scene.get(), scene_selection.get(), command_history.get()));
  panels.push_back(std::make_unique<AssetBrowserPanel>(project_assets.get()));
  panels.push_back(std::make_unique<LogsPanel>(context));

  return mole::ok();
}

void WorkspaceState::update() {
  project_asset_pipeline->update();
  if (scene) scene->update();
}

void WorkspaceState::end_frame() {
  if (scene) scene->end_frame();
}

Result<void> WorkspaceState::load_scene(std::string_view path) {
  MOLE_TRY_ASSIGN(UUID scene_asset_uuid, project_assets->resolve(path, EAssetType::Scene));
  MOLE_TRY_ASSIGN(AssetHandle<SceneAsset> scene_asset, asset_manager->acquire<SceneAsset>(scene_asset_uuid), "scene {}", path);
  MOLE_TRY_ASSIGN(scene, scene_factory->instantiate_scene(scene_asset), "scene {}", path);

  return mole::ok();
}

Result<void> WorkspaceState::render() {
  auto dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
  
  for (auto& panel : panels) {
    auto r_render_panel = panel->render(dockspace_id);
    if (!r_render_panel) {
      logger->error(r_render_panel.failure(), "Failed to render panel");
    }
  }
  
  return mole::ok();
}

} // mole