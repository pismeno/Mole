#pragma once

#include "editor/states/ieditor_state.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "editor/states/workspace/idocument_opener.hpp"
#include "editor/states/workspace/iopen_documents.hpp"
#include "utils/result.hpp"

namespace mole {

struct EditorContext;
class CommandHistory;
class CommandTimeline;
class Project;
class ProjectAssets;
class ProjectAssetPipeline;
class IEditorPanel;
class IEditorTab;
class ImGuiWorkspaceModals;
class AssetManager;
class MaterialPool;
class Logger;
class MaterialSession;
class SceneSession;

class WorkspaceState : public IEditorState, public IDocumentOpener, public IOpenDocuments {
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
  /**
   * @brief Queues opening a material in the material tab, applied at the start of the next update(). Opening another
   * material saves and replaces the open one; a failed open keeps it.
   */
  void request_material_open(std::string path) override;

  [[nodiscard]] bool is_material_open(UUID uuid) const override;

  static Result<std::unique_ptr<WorkspaceState>> create(std::unique_ptr<Project> project, const EditorContext& context);
private:
  explicit WorkspaceState(const EditorContext& context);

  Result<void> create_panels();
  Result<std::unique_ptr<SceneSession>> create_scene_session(std::string_view path);
  void apply_pending_scene_load();
  void apply_pending_material_open();
  /** @brief Saves and closes the material tab if its close button was clicked, otherwise updates it. */
  void update_material_session();
  /** @brief The tab that gets the shortcuts: the selected one, or the scene when no tab is selected (hidden host). */
  [[nodiscard]] IEditorTab* get_shortcut_tab() const;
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
  // After scene_session and, like it, destroyed before command_timeline: its CommandHistory unregisters from it
  std::unique_ptr<MaterialSession> material_session;
  std::optional<std::string> pending_material_path;
  std::vector<std::unique_ptr<IEditorPanel>> panels;

  const EditorContext* context;
  AssetManager* asset_manager;
  MaterialPool* material_pool;
  Logger* logger;
};

} // mole
