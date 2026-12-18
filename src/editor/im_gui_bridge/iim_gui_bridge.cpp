#include "editor/iim_gui_bridge.hpp"

#include <format>

#include "utils/result.hpp"

#if defined(MOLE_PLATFORM_WINDOWS)
#include "win32_vulkan_im_gui_bridge.hpp"
#endif

namespace mole {

Result<std::unique_ptr<IImGuiBridge>> IImGuiBridge::create(const ImGuiBridgeOptions& options, const EditorContext& context) {
  switch (options.renderer_type) {
    case ERendererType::Vulkan: {
#if defined(MOLE_PLATFORM_WINDOWS)
      MOLE_TRY_ASSIGN(std::unique_ptr<IImGuiBridge> bridge, Win32VulkanImGuiBridge::create(context, options.native_window_handle, options.presenter));
      return bridge;
#else
      return mole::fail("Vulkan ImGui bridge is only supported on Windows");
#endif
    }
    case ERendererType::DirectX: {
      return mole::fail("DirectX ImGui bridge is not yet implemented");
    }
  }
  return mole::fail(std::format("Unknown renderer type {}", static_cast<int>(options.renderer_type)));
}

} // mole
