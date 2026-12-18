#pragma once

#include "editor/states/workspace/ieditor_tab.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "editor/states/workspace/material_context.hpp"
#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
class CommandHistory;
class CommandTimeline;
class IEditorPanel;
class Logger;
class MaterialDocument;
class MaterialPool;
class ProjectAssets;
struct EditorContext;

/**
 * @brief The material editor tab: one open material with its preview, shader and property panels and its own undo
 * history, created and replaced as a unit.
 *
 * While open, the material's MaterialPool entry is the source of truth: edits go straight into it (so the scene shows
 * them live too) and are auto-saved to the source file, and the asset pipeline doesn't reload the entry from source.
 * Edits made to the file outside the editor are therefore ignored while the tab is open.
 */
class MaterialSession : public IEditorTab {
public:
  /** @brief Opens the material and creates its panels and history (registered with command_timeline). */
  static Result<std::unique_ptr<MaterialSession>> create(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, std::string material_asset_path);
  ~MaterialSession() override;

  /** @brief Auto-saves when the material changed since the last save and no widget is being edited. */
  void update() override;
  void end_frame() override;

  /** @brief Runs undo (Ctrl+Z) and redo (Ctrl+Y) through the ActionRegistry. A focused or dragged widget keeps them. */
  Result<void> handle_shortcuts() override;

  /**
   * @brief Draws the material tab item (with a close button). When the tab is shown, submits the tab's own dockspace and
   * renders the material panels into it; otherwise only keeps that dockspace alive. dockspace_id (the host's) is unused.
   */
  Result<void> render(uint32_t dockspace_id) override;

  /** @brief No material modals yet. */
  Result<void> render_modals() override;

  [[nodiscard]] bool is_selected() const override;

  /** @brief Whether the user clicked the tab's close button in the last render. */
  [[nodiscard]] bool is_close_requested() const;

  [[nodiscard]] const MaterialDocument& get_document() const;

  /** @brief Saves now, whether or not anything changed; for closing or replacing the tab. Failures are logged. */
  void save_now();

private:
  explicit MaterialSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline);

  /** @brief Saves and logs a failure; saved_version is updated either way, so a failed save isn't retried every frame. */
  void save();

  /** @brief Rebuilds the tab's dockspace as the default layout: preview on the left, shaders over properties on the right. */
  void build_default_layout(uint32_t dockspace_id);

  std::unique_ptr<MaterialDocument> material_document;
  std::unique_ptr<CommandHistory> command_history;
  MaterialContext material_context{};
  std::vector<std::unique_ptr<IEditorPanel>> panels;
  uint32_t saved_version = 0;
  bool selected = false;
  /** @brief Selects the tab on its first render, so a newly opened material comes to the front. */
  bool select_requested = true;
  /** @brief Whether the tab's dockspace was checked for the default layout; done once, on the first visible frame. */
  bool layout_checked = false;
  bool close_requested = false;
  bool edit_in_progress = false;

  ProjectAssets* project_assets;
  CommandTimeline* command_timeline;

  const EditorContext* editor_context;
  ActionRegistry* action_registry;
  MaterialPool* material_pool;
  Logger* logger;
};

} // mole
