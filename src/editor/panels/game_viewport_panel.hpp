#pragma once

#include <cstdint>

#include "editor/ieditor_panel.hpp"
#include "rendering/renderer_types.hpp"
#include "utils/result.hpp"

namespace mole {

class IRenderer;
class RenderGatherer;
class Scene;
class IImGuiBridge;
struct EditorContext;
  
class GameViewportPanel : public IEditorPanel {
public:
  static constexpr float PPU = 32.0f; // TODO move into some sort of settings

  explicit GameViewportPanel(const EditorContext& context, Scene* scene);
  ~GameViewportPanel() override;
  
  Result<void> render(uint32_t dockspace_id) override;
private:
  Result<void> render_game_viewport();
  ViewData calculate_view_data(float width, float height);

  bool viewport_rendered = false;
  
  RenderTargetID viewport_target = RenderTargetID::INVALID;
  Scene* scene;
  
  IRenderer* renderer;
  RenderGatherer* render_gatherer;
  IImGuiBridge* im_gui_bridge;
};
  
} // mole