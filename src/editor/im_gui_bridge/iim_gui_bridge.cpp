#include "editor/iim_gui_bridge.hpp"

#if defined(MOLE_PLATFORM_WINDOWS)
#include "win32_vulkan_im_gui_bridge.hpp"
#endif
#include "utils/result.hpp"

namespace mole {

Result<std::unique_ptr<IImGuiBridge>> IImGuiBridge::create(const ImGuiBridgeOptions& options,
                                                           const EditorContext& context) {
  switch (options.renderer_type) {
    case ERendererType::Vulkan: {
#if defined(MOLE_PLATFORM_WINDOWS)
      MOLE_TRY_ASSIGN(std::unique_ptr<IImGuiBridge> bridge, Win32VulkanImGuiBridge::create(context, options.native_window_handle, options.presenter));
      return bridge;
#else
      return mole::fail("Vulkan ImGui bridge is only supported on Windows");
#endif
    }
    default:
      return mole::fail("Unsupported renderer type for ImGui bridge");
  }
}

} // mole
