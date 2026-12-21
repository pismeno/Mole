#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include "utils/result.hpp"

namespace mole {

/**
 * @brief A tab of the editor host: one open document (scene, material, ...) with its own dockspace and panels.
 * render(dockspace_id) comes from IEditorPanel. Call it every frame, even when the tab or the host window is hidden,
 * so the tab keeps its dockspace alive.
 */
class IEditorTab : public IEditorPanel {
public:
  ~IEditorTab() override = default;

  /** @brief Runs once per frame, before render. A failure is logged by the caller and the tab stays open. */
  virtual Result<void> update() = 0;
  virtual void end_frame() = 0;
  /** @brief Queues this tab's shortcut actions. Call inside an ImGui frame, before the tabs render. */
  virtual Result<void> handle_shortcuts() = 0;
  /** @brief Draws this tab's modals. Call once per frame, after all panels and tabs. */
  virtual Result<void> render_modals() = 0;
  /** @brief Whether this tab's tab item was the selected one in the last render. Shortcuts go only to the selected tab. */
  [[nodiscard]] virtual bool is_selected() const = 0;
};

} // mole
