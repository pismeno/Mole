#pragma once

#include "editor/states/ieditor_state.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "editor/states/workspace/iscene_switcher.hpp"
#include "utils/result.hpp"

namespace mole {

struct EditorContext;
class CommandHistory;
class CommandTimeline;
class Project;
class ProjectAssets;
class ProjectAssetPipeline;
class IEditorPanel;
class ImGuiWorkspaceModals;
class AssetManager;
class Logger;
class SceneSession;

class WorkspaceState : public IEditorState, public ISceneSwitcher {
public:
  ~WorkspaceState() override;

  void update() override;
  Result<void> render() override;
  void end_frame() override;
  [[nodiscard]] std::unique_ptr<IEditorState> take_next_state() override;

  const Project& get_project() const;
  const ProjectAssets& get_project_assets() const;

  /** @brief Queues a scene switch, applied at the start of the next update(). A failed load keeps the current scene. */
  void request_scene_load(std::string path) override;

  static Result<std::unique_ptr<WorkspaceState>> create(std::unique_ptr<Project> project, const EditorContext& context);
private:
  explicit WorkspaceState(const EditorContext& context);

  Result<void> create_panels();
  Result<std::unique_ptr<SceneSession>> create_scene_session(std::string_view path);
  void apply_pending_scene_load();
  /**
   * @brief Draws the "Editor Tabs" host window with its tab bar and renders every tab, even when the host is hidden, so
   * hidden tabs keep their dockspaces alive.
   */
  Result<void> render_editor_tabs();
  void render_panels(std::span<const std::unique_ptr<IEditorPanel>> panels_to_render, uint32_t dockspace_id);

  std::unique_ptr<Project> project;
  std::unique_ptr<ProjectAssets> project_assets;
  std::unique_ptr<ProjectAssetPipeline> project_asset_pipeline;
  std::unique_ptr<CommandTimeline> command_timeline;
  std::unique_ptr<CommandHistory> asset_history;
  std::unique_ptr<ImGuiWorkspaceModals> workspace_modals;

  std::unique_ptr<SceneSession> scene_session;
  std::optional<std::string> pending_scene_path;
  std::vector<std::unique_ptr<IEditorPanel>> panels;

  const EditorContext* context;
  AssetManager* asset_manager;
  Logger* logger;
};

} // mole
