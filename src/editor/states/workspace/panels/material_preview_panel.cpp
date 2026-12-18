#include "editor/states/workspace/panels/material_preview_panel.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/iim_gui_bridge.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/material_context.hpp"
#include "editor/states/workspace/material_document.hpp"
#include "rendering/irenderer.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/render_commands.hpp"
#include "resources/view_data.hpp"
#include "utils/result.hpp"

namespace mole {

MaterialPreviewPanel::MaterialPreviewPanel(const EditorContext& context, const MaterialContext& material_context) :
  material_document(material_context.material_document),
  renderer(context.rendering_context->renderer),
  im_gui_bridge(context.im_gui_bridge) {}

Result<std::unique_ptr<MaterialPreviewPanel>> MaterialPreviewPanel::create(const EditorContext& context, const MaterialContext& material_context) {
  std::unique_ptr<MaterialPreviewPanel> panel(new MaterialPreviewPanel(context, material_context));
  MOLE_TRY_ASSIGN(panel->preview_target, panel->renderer->create_render_target(RenderTargetOptions{
    .width = 1,
    .height = 1
  }));
  return std::move(panel);
}

MaterialPreviewPanel::~MaterialPreviewPanel() {
  im_gui_bridge->release_texture(preview_target);
  (void)renderer->destroy(preview_target);
}

Result<void> MaterialPreviewPanel::render(uint32_t dockspace_id) {
  ImGui::SetNextWindowDockID(dockspace_id, ImGuiCond_FirstUseEver);
  std::optional<ImGuiPanelScope> panel;
  {
    ImGuiStyleVarScope padding{ImGuiStyleVar_WindowPadding, 0.0f, 0.0f};
    panel.emplace(WINDOW_NAME);
  }
  if (*panel) {
    MOLE_TRY(render_preview());
  }
  return mole::ok();
}

Result<void> MaterialPreviewPanel::render_preview() {
  const ImVec2 available = ImGui::GetContentRegionAvail();
  const uint32_t width = static_cast<uint32_t>((std::max)(1.0f, available.x));
  const uint32_t height = static_cast<uint32_t>((std::max)(1.0f, available.y));

  MOLE_TRY_ASSIGN(const RenderTargetInfo info, renderer->get_info(preview_target));
  if (info.width != width || info.height != height) {
    MOLE_TRY(renderer->resize(preview_target, width, height));
    preview_rendered = false;
  }

  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Pixel space, y down, like the game viewport's camera-less fallback
  ViewData view_data{};
  view_data.projection = glm::ortho(0.0f, w, h, 0.0f, -1.0f, 1.0f);
  view_data.view = glm::mat4(1.0f);
  view_data.view_projection = view_data.projection * view_data.view;

  PassOptions pass_options{
    .view_data = view_data,
    .clear_color = glm::vec4(0.15f, 0.15f, 0.15f, 1.0f)
  };

  // A centered square. The engine's quad vertex shaders span the unit square 0..1, so the translation is the top-left
  // corner; a material with its own vertex shader may place the quad differently
  const float side = 0.8f * (std::min)(w, h);
  glm::mat3 transform(1.0f);
  transform[0][0] = side;
  transform[1][1] = side;
  transform[2][0] = (w - side) * 0.5f;
  transform[2][1] = (h - side) * 0.5f;

  MOLE_TRY_ASSIGN(bool pass_open, renderer->begin_pass(preview_target, pass_options));
  if (pass_open) {
    renderer->submit(RenderQuadCommand{
      .transform = transform,
      .material_id = material_document->get_material_id(),
      .z_index = 0
    });
    MOLE_TRY(renderer->end_pass());
    preview_rendered = true;
  }

  if (!preview_rendered) return mole::ok(); // never sample an RT whose layout is still undefined

  MOLE_TRY_ASSIGN(const uint64_t texture_id, im_gui_bridge->get_texture_id(preview_target));
  ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture_id)), ImVec2(w, h));

  return mole::ok();
}

} // mole
