#include "game_viewport_panel.hpp"

#include <imgui.h>
#include <glm/gtc/matrix_transform.hpp>

#include "editor/iim_gui_bridge.hpp"
#include "editor/editor_context.hpp"
#include "node_system/scene.hpp"
#include "node_system/render_gatherer.hpp"
#include "node_system/node_system_context.hpp"
#include "rendering/irenderer.hpp"
#include "rendering/rendering_context.hpp"
#include "utils/result.hpp"

namespace mole {

GameViewportPanel::GameViewportPanel(const EditorContext& context, Scene* scene) : 
  renderer(context.rendering_context->renderer),
  render_gatherer(context.node_system_context->render_gatherer), 
  im_gui_bridge(context.im_gui_bridge),
  scene(scene) {}

Result<std::unique_ptr<GameViewportPanel>> GameViewportPanel::create(const EditorContext& context, Scene* scene) {
  std::unique_ptr<GameViewportPanel> panel(new GameViewportPanel(context, scene));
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
  const bool visible = ImGui::Begin("Game Viewport");
  ImGui::PopStyleVar();
  Result<void> r_viewport = visible ? render_game_viewport() : mole::ok();
  ImGui::End(); // always matched, even on failure
  return r_viewport;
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

  PassOptions pass_options{
    .view_data = calculate_view_data(static_cast<float>(width), static_cast<float>(height)),
    .clear_color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)
  };

  MOLE_TRY_ASSIGN(bool pass_open, renderer->begin_pass(viewport_target, pass_options));
  if (pass_open) {
    if (scene) renderer->submit(render_gatherer->gather_render_commands(*scene));
    MOLE_TRY(renderer->end_pass());
    viewport_rendered = true;
  }

  if (!viewport_rendered) return mole::ok(); // never sample an RT whose layout is still undefined

  MOLE_TRY_ASSIGN(const uint64_t texture_id, im_gui_bridge->get_texture_id(viewport_target));
  ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture_id)), ImVec2(static_cast<float>(width), static_cast<float>(height)));

  return mole::ok();
}

ViewData GameViewportPanel::calculate_view_data(float width, float height) {
  ViewData view_data{};

  if (!scene) return view_data;
  
  auto* camera_manager = scene->get_manager<CameraManager>();
  auto* transform_manager = scene->get_manager<TransformManager>();
  (void)transform_manager;

  NodeID active_cam = camera_manager->get_active_camera_node();
  if (active_cam == NodeID::INVALID) {
    float world_width = width / PPU;
    float world_height = height / PPU;
    view_data.projection = glm::ortho(0.0f, world_width, world_height, 0.0f, -1.0f, 1.0f);
    view_data.view = glm::mat4(1.0f);
    view_data.viewProjection = view_data.projection * view_data.view;

    return view_data;
  }
  auto r_cam = camera_manager->get_camera(active_cam);
  
  if (!r_cam) return view_data;
  
  Camera cam = r_cam.value();

  // Dynamically adjust aspect ratio based on window size
  cam.aspect_ratio = width / height;
  auto r_set_cam = camera_manager->set_camera(active_cam, cam); // Write it back
  (void)r_set_cam;

  float half_h = (cam.size / cam.zoom) * 0.5f;
  float half_w = half_h * cam.aspect_ratio;

  // Vulkan projection (orthoZO), Y-axis swap applied via half_h parameters
  view_data.projection = glm::orthoZO(-half_w, half_w, half_h, -half_h, cam.near_plane, cam.far_plane);

  glm::mat4 view = glm::mat4(1.0f);

  // Retrieve position from transform manager if implemented
  glm::vec2 cam_pos{0.0f, 0.0f};

  // Transform logic (Rotation would go here if needed)
  view = glm::translate(view, glm::vec3(-cam_pos.x, -cam_pos.y, 0.0f));

  view_data.view = view;
  view_data.viewProjection = view_data.projection * view_data.view;

  return view_data;
}

} // mole