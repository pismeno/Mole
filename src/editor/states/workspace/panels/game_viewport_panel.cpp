#include "editor/states/workspace/panels/game_viewport_panel.hpp"

#include <cmath>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/iim_gui_bridge.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "node_system/managers/camera_manager.hpp"
#include "node_system/managers/transform_manager.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/render_gatherer.hpp"
#include "node_system/scene.hpp"
#include "rendering/irenderer.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/render_commands.hpp"
#include "utils/result.hpp"

namespace mole {

GameViewportPanel::GameViewportPanel(const EditorContext& context, const SceneContext& scene_context) :
  scene(scene_context.scene),
  renderer(context.rendering_context->renderer),
  render_gatherer(context.node_system_context->render_gatherer),
  im_gui_bridge(context.im_gui_bridge) {}

Result<std::unique_ptr<GameViewportPanel>> GameViewportPanel::create(const EditorContext& context, const SceneContext& scene_context) {
  std::unique_ptr<GameViewportPanel> panel(new GameViewportPanel(context, scene_context));
  MOLE_TRY_ASSIGN(panel->viewport_target, panel->renderer->create_render_target(RenderTargetOptions{
    .width = 1,
    .height = 1
  }));
  return std::move(panel);
}

GameViewportPanel::~GameViewportPanel() {
  im_gui_bridge->release_texture(viewport_target);
  (void)renderer->destroy(viewport_target);
}

Result<void> GameViewportPanel::render(uint32_t dockspace_id) {
  ImGui::SetNextWindowDockID(dockspace_id, ImGuiCond_FirstUseEver);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGuiPanelScope panel{WINDOW_NAME};
  ImGui::PopStyleVar();
  if (panel) {
    MOLE_TRY(render_game_viewport());
  }
  return mole::ok();

}

Result<void> GameViewportPanel::render_game_viewport() {
  const ImVec2 available = ImGui::GetContentRegionAvail();
  const uint32_t width = static_cast<uint32_t>((std::max)(1.0f, available.x));
  const uint32_t height = static_cast<uint32_t>((std::max)(1.0f, available.y));

  MOLE_TRY_ASSIGN(const RenderTargetInfo info, renderer->get_info(viewport_target));
  if (info.width != width || info.height != height) {
    MOLE_TRY(renderer->resize(viewport_target, width, height));
    viewport_rendered = false;
  }

  // Everything fallible runs before begin_pass, so a failure never leaves a pass open on the renderer
  MOLE_TRY_ASSIGN(const ViewData view_data, calculate_view_data(static_cast<float>(width), static_cast<float>(height)));
  MOLE_TRY_ASSIGN(const std::vector<RenderQuadCommand> commands, render_gatherer->gather_render_commands(*scene));

  PassOptions pass_options{
    .view_data = view_data,
    .clear_color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)
  };

  MOLE_TRY_ASSIGN(bool pass_open, renderer->begin_pass(viewport_target, pass_options));
  if (pass_open) {
    renderer->submit(commands);
    MOLE_TRY(renderer->end_pass());
    viewport_rendered = true;
  }

  if (!viewport_rendered) return mole::ok(); // never sample an RT whose layout is still undefined

  MOLE_TRY_ASSIGN(const uint64_t texture_id, im_gui_bridge->get_texture_id(viewport_target));
  ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture_id)), ImVec2(static_cast<float>(width), static_cast<float>(height)));

  return mole::ok();
}

Result<ViewData> GameViewportPanel::calculate_view_data(float width, float height) {
  ViewData view_data{};

  MOLE_TRY_ASSIGN(CameraManager& camera_manager, scene->get_manager<CameraManager>());
  MOLE_TRY_ASSIGN(TransformManager& transform_manager, scene->get_manager<TransformManager>());

  NodeID active_cam = camera_manager.get_active_camera_node();
  if (active_cam == NodeID::INVALID) {
    float world_width = width / PPU;
    float world_height = height / PPU;
    view_data.projection = glm::ortho(0.0f, world_width, world_height, 0.0f, -1.0f, 1.0f);
    view_data.view = glm::mat4(1.0f);
    view_data.view_projection = view_data.projection * view_data.view;

    return view_data;
  }
  MOLE_TRY_ASSIGN(Camera cam, camera_manager.get_camera(active_cam), "active camera");

  // Dynamically adjust aspect ratio based on window size
  cam.aspect_ratio = width / height;
  MOLE_TRY(camera_manager.set_camera(active_cam, cam)); // Write it back

  float half_h = cam.size * 0.5f;
  float half_w = half_h * cam.aspect_ratio;

  // Vulkan projection (orthoZO), Y-axis swap applied via half_h parameters
  view_data.projection = glm::orthoZO(-half_w, half_w, half_h, -half_h, cam.near_plane, cam.far_plane);

  // View is the full inverse of the camera's 2D world transform, so the camera node's scale, shear and rotation
  // affect the view the same way they affect any other node.
  glm::mat4 view = glm::mat4(1.0f);
  if (transform_manager.has_transform(active_cam)) {
    const glm::mat3& world = transform_manager.get_global_matrix(active_cam);

    if (std::abs(glm::determinant(world)) > 1e-6f) {
      const glm::mat3 inv = glm::inverse(world);
      view[0] = glm::vec4(inv[0][0], inv[0][1], 0.0f, 0.0f);
      view[1] = glm::vec4(inv[1][0], inv[1][1], 0.0f, 0.0f);
      view[3] = glm::vec4(inv[2][0], inv[2][1], 0.0f, 1.0f);
    } else {
      // Degenerate (e.g. zero scale), fall back to translation only
      view = glm::translate(view, glm::vec3(-world[2][0], -world[2][1], 0.0f));
    }
  }

  view_data.view = view;
  view_data.view_projection = view_data.projection * view_data.view;

  return view_data;
}

} // mole
