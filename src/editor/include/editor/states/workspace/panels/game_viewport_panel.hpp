#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include <cstdint>
#include <memory>

#include "resources/view_data.hpp"
#include "rendering/renderer_types.hpp"
#include "utils/result.hpp"

namespace mole {

class IRenderer;
class RenderGatherer;
class Scene;
class IImGuiBridge;
struct EditorContext;
struct SceneContext;

class GameViewportPanel : public IEditorPanel {
public:
  static constexpr const char* WINDOW_NAME = "Game Viewport";
  static constexpr float PPU = 32.0f; // TODO move into some sort of settings

  static Result<std::unique_ptr<GameViewportPanel>> create(const EditorContext& context, const SceneContext& scene_context);
  ~GameViewportPanel() override;

  Result<void> render(uint32_t dockspace_id) override;
private:
  explicit GameViewportPanel(const EditorContext& context, const SceneContext& scene_context);

  Result<void> render_game_viewport();
  /** @brief Fails when the scene type lacks a camera or transform manager, or the active camera can't be read or written. */
  Result<ViewData> calculate_view_data(float width, float height);

  RenderTargetID viewport_target;
  bool viewport_rendered = false;

  Scene* scene;

  IRenderer* renderer;
  RenderGatherer* render_gatherer;
  IImGuiBridge* im_gui_bridge;
};


} // mole
