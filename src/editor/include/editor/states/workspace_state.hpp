#pragma once

#include "editor/states/ieditor_state.hpp"

#include <memory>
#include <string_view>

#include "rendering/renderer_types.hpp"
#include "resources/view_data.hpp"
#include "utils/result.hpp"

namespace mole {

struct EditorContext;
class CommandHistory;
class Project;
class ProjectAssets;
class ProjectAssetPipeline;
class IEditorPanel;
class Scene;
class SceneSelection;
class AssetManager;
class Logger;
class SceneFactory;
class RenderGatherer;
class IImGuiBridge;
class IRenderer;

class WorkspaceState : public IEditorState {
public:
  ~WorkspaceState() override;

  void update() override;
  Result<void> render() override;
  void end_frame() override;

  const Project& get_project() const;
  const ProjectAssets& get_project_assets() const;

  static Result<std::unique_ptr<WorkspaceState>> create(std::unique_ptr<Project> project, const EditorContext& context);

private:
  explicit WorkspaceState(const EditorContext& context);

  Result<void> create_panels(const EditorContext& context);

  Result<void> load_scene(std::string_view path);
  Result<void> render_game_viewport();

  std::unique_ptr<Project> project;
  std::unique_ptr<ProjectAssets> project_assets;
  std::unique_ptr<ProjectAssetPipeline> project_asset_pipeline;

  std::unique_ptr<Scene> scene;
  std::unique_ptr<SceneSelection> scene_selection;
  std::unique_ptr<CommandHistory> command_history;
  std::vector<std::unique_ptr<IEditorPanel>> panels;

  AssetManager* asset_manager;
  Logger* logger;
  SceneFactory* scene_factory;
};

} // mole
