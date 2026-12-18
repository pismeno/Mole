#include "rendering/irenderer.hpp"

#include <format>
#include <memory>
#include <utility>

#include "rendering/rendering_context.hpp"
#include "utils/result.hpp"

#ifdef MOLE_PLATFORM_WINDOWS
#include "rendering/vulkan/vulkan_renderer.hpp"
#endif

namespace mole {

Result<std::unique_ptr<IRenderer>> IRenderer::create(ERendererType type, const RenderingContext& context) {
  switch (type) {
    case ERendererType::Vulkan: {
#ifdef MOLE_PLATFORM_WINDOWS
      MOLE_TRY_ASSIGN(std::unique_ptr<IRenderer> renderer, VulkanRenderer::create(context));
      return renderer;
#else
      return mole::fail("Vulkan renderer is only supported on Windows");
#endif
    }
    case ERendererType::DirectX: {
      return mole::fail("DirectX renderer is not yet implemented");
    }
  }
  return mole::fail(std::format("Unknown renderer type {}", static_cast<int>(type)));
}

} // mole
