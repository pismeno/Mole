#include "win32_vulkan_im_gui_bridge.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <glm/glm.hpp>
#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_win32.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_win32.h>

#include "editor/editor_context.hpp"
#include "osal/ifile_system.hpp"
#include "osal/os_context.hpp"
#include "rendering/irenderer.hpp"
#include "rendering/renderer_types.hpp"
#include "rendering/rendering_context.hpp"
#include "utils/result.hpp"

static_assert(sizeof(ImTextureID) == sizeof(uint64_t));
static_assert(sizeof(ImGuiID) == sizeof(uint32_t));

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

WNDPROC g_original_wndproc = nullptr;

LRESULT CALLBACK imgui_wndproc_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
    return true;
  }
  return CallWindowProc(g_original_wndproc, hwnd, msg, wparam, lparam);
}

int create_vk_surface(ImGuiViewport* viewport, ImU64 vk_instance, const void* vk_allocator, ImU64* out_vk_surface) {
  VkWin32SurfaceCreateInfoKHR create_info{};
  create_info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
  create_info.hwnd = static_cast<HWND>(viewport->PlatformHandleRaw);
  create_info.hinstance = ::GetModuleHandle(nullptr);
  return static_cast<int>(vkCreateWin32SurfaceKHR(reinterpret_cast<VkInstance>(vk_instance), &create_info, static_cast<const VkAllocationCallbacks*>(vk_allocator), reinterpret_cast<VkSurfaceKHR*>(out_vk_surface)));
}

} // namespace

namespace mole {

namespace {

void load_font(IFileSystem* file_system, ImGuiIO& io) {
  ImFontConfig font_cfg;
  font_cfg.OversampleH = 3;
  font_cfg.OversampleV = 2;
  font_cfg.PixelSnapH = true;

  auto r_resolve_ttf = file_system->resolve("editor://font.ttf");
  assert(r_resolve_ttf);
  std::filesystem::path ttf_path = std::move(r_resolve_ttf.value());

  ImFont* font = io.Fonts->AddFontFromFileTTF(reinterpret_cast<const char*>(ttf_path.u8string().c_str()), 15.5f, &font_cfg);
  if (!font) {
    io.Fonts->AddFontDefault();
  }
}

} // namespace

Win32VulkanImGuiBridge::Win32VulkanImGuiBridge(const EditorContext& context, void* window_handle, PresenterID presenter) :
  window_handle(window_handle),
  presenter(presenter),
  frames_in_flight(context.rendering_context->renderer->get_backend_info().frames_in_flight),
  renderer(context.rendering_context->renderer) {}

Win32VulkanImGuiBridge::~Win32VulkanImGuiBridge() {
  if (g_original_wndproc && window_handle) {
    SetWindowLongPtr(static_cast<HWND>(window_handle), GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_original_wndproc));
    g_original_wndproc = nullptr;
  }
  auto device = renderer->get_native_handle<VkDevice>(ERendererNativeHandle::Device);
  if (device != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(device);
  }
  ImGui_ImplVulkan_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
}

Result<std::unique_ptr<Win32VulkanImGuiBridge>> Win32VulkanImGuiBridge::create(const EditorContext& context, void* window_handle, PresenterID presenter) {
  std::unique_ptr<Win32VulkanImGuiBridge> bridge(new Win32VulkanImGuiBridge(context, window_handle, presenter));
  IFileSystem* file_system = context.os_context->file_system;

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.IniFilename = nullptr;

  auto r_resolve_ini = file_system->resolve("editor://d_imgui.ini");
  assert(r_resolve_ini);
  std::filesystem::path ini_path = std::move(r_resolve_ini.value());
  ImGui::LoadIniSettingsFromDisk(reinterpret_cast<const char*>(ini_path.u8string().c_str()));

  load_font(file_system, io);

  ImGui::StyleColorsDark();

  if (!ImGui_ImplWin32_Init(bridge->window_handle)) {
    ImGui::DestroyContext();
    return mole::fail("Failed to initialize ImGui Win32 backend");
  }

  g_original_wndproc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(static_cast<HWND>(bridge->window_handle), GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(imgui_wndproc_hook)));

  ImGui::GetPlatformIO().Platform_CreateVkSurface = create_vk_surface;

  const RendererBackendInfo backend_info = bridge->renderer->get_backend_info();
  MOLE_TRY_ASSIGN(const PresenterInfo presenter_info, bridge->renderer->get_info(bridge->presenter));

  VkFormat color_format = static_cast<VkFormat>(presenter_info.native_format);

  VkPipelineRenderingCreateInfoKHR pipeline_rendering_create_info{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
    .pNext = nullptr,
    .viewMask = 0,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &color_format,
    .depthAttachmentFormat = VK_FORMAT_UNDEFINED,
    .stencilAttachmentFormat = VK_FORMAT_UNDEFINED
  };

  ImGui_ImplVulkan_InitInfo init_info{
    .ApiVersion = VK_API_VERSION_1_3,
    .Instance = bridge->renderer->get_native_handle<VkInstance>(ERendererNativeHandle::Instance),
    .PhysicalDevice = bridge->renderer->get_native_handle<VkPhysicalDevice>(ERendererNativeHandle::PhysicalAdapter),
    .Device = bridge->renderer->get_native_handle<VkDevice>(ERendererNativeHandle::Device),
    .QueueFamily = backend_info.graphics_queue_family,
    .Queue = bridge->renderer->get_native_handle<VkQueue>(ERendererNativeHandle::GraphicsQueue),
    .DescriptorPoolSize = 64,
    .MinImageCount = 2,
    .ImageCount = (std::max)(2u, presenter_info.image_count),
    .UseDynamicRendering = true
  };
  init_info.PipelineInfoMain.PipelineRenderingCreateInfo = pipeline_rendering_create_info;

  if (!ImGui_ImplVulkan_Init(&init_info)) {
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    return mole::fail("Failed to initialize ImGui Vulkan backend");
  }

  return std::move(bridge);
}

void Win32VulkanImGuiBridge::begin_frame() {
  ++frame_count;
  free_retired_textures();

  ImGui_ImplVulkan_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();
}

Result<uint64_t> Win32VulkanImGuiBridge::get_texture_id(RenderTargetID target) {
  auto image_view = renderer->get_native_handle<VkImageView>(target, ERenderTargetNativeHandle::ImageView);
  if (image_view == VK_NULL_HANDLE) return mole::fail("Render target has no image view (stale or presenter-owned)");

  auto it = textures.find(target);
  if (it != textures.end()) {
    if (it->second.image_view == image_view) return reinterpret_cast<uint64_t>(it->second.descriptor_set);
    retired_textures.push_back(RetiredTexture{
      .retire_after_frame = frame_count + frames_in_flight,
      .descriptor_set = it->second.descriptor_set
    });
    textures.erase(it);
  }

  VkDescriptorSet descriptor_set = ImGui_ImplVulkan_AddTexture(image_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  if (descriptor_set == VK_NULL_HANDLE) return mole::fail("Failed to allocate ImGui texture descriptor set");

  textures.emplace(target, Texture{
    .image_view = image_view,
    .descriptor_set = descriptor_set
  });
  return reinterpret_cast<uint64_t>(descriptor_set);
}

void Win32VulkanImGuiBridge::release_texture(RenderTargetID target) {
  auto it = textures.find(target);
  if (it == textures.end()) return;
  retired_textures.push_back(RetiredTexture{
    .retire_after_frame = frame_count + frames_in_flight,
    .descriptor_set = it->second.descriptor_set
  });
  textures.erase(it);
}

void Win32VulkanImGuiBridge::free_retired_textures() {
  std::erase_if(retired_textures, [this](const RetiredTexture& retired) {
    if (retired.retire_after_frame > frame_count) return false;
    ImGui_ImplVulkan_RemoveTexture(retired.descriptor_set);
    return true;
  });
}

Result<void> Win32VulkanImGuiBridge::end_frame() {
  ImGui::Render();

  ImDrawData* draw_data = ImGui::GetDrawData();
  if (draw_data) {
    PassOptions pass_options{
      .clear_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)
    };
    MOLE_TRY_ASSIGN(bool pass_open, renderer->begin_pass(renderer->get_render_target(presenter), pass_options));
    if (pass_open) {
      auto command_buffer = renderer->get_native_handle<VkCommandBuffer>(ERendererNativeHandle::ActiveCommandBuffer);
      ImGui_ImplVulkan_RenderDrawData(draw_data, command_buffer);
      MOLE_TRY(renderer->end_pass());
    }
  }

  ImGuiIO& io = ImGui::GetIO();
  if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
  }

  return mole::ok();
}

} // mole
