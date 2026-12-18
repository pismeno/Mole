#include "rendering/material_packer.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <variant>
#include <vector>

#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "rendering/bindless_texture_registry.hpp"
#include "rendering/material_shader_layout.hpp"
#include "rendering/packed_material.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/resources_context.hpp"

namespace mole {

MaterialPacker::MaterialPacker(const RenderingContext& rendering_context) :
  bindless_texture_registry(rendering_context.bindless_texture_registry),
  logger(rendering_context.resources_context->os_context->logger) {}

size_t MaterialPacker::packed_size(const MaterialProperty& property) {
  return std::visit([](const auto& value) -> size_t {
    using T = std::decay_t<decltype(value)>;

    // Textures become a uint32_t bindless index, everything else is copied as is
    if constexpr (std::is_same_v<T, AssetHandle<ImageAsset>>) {
      return sizeof(uint32_t);
    } else {
      return sizeof(T);
    }
  }, property);
}

PackedMaterial MaterialPacker::pack(const Material& material, const MaterialShaderLayout& layout) const {
  std::vector<std::byte> buffer(layout.total_size, std::byte{0});
  std::vector<AssetHandle<ImageAsset>> referenced_textures;

  for (const auto& [prop_name, prop_value] : material.properties) {
    auto it = layout.properties.find(prop_name); // Look up the property in the layout map

    if (it == layout.properties.end()) { // If the shader compiler optimized this property out, safely skip it.
      continue;
    }

    const ShaderPropertyLayout& prop_layout = it->second;

    size_t value_size = packed_size(prop_value);

    // A mismatch means the material and shader disagree on the type (e.g. after a shader hot reload). Writing anyway
    // would overflow the buffer or leave a partial value, so skip it. std430 member sizes equal glm's, so correct
    // materials never get here. The bounds check only guards against reflector bugs.
    if (value_size != prop_layout.size || static_cast<size_t>(prop_layout.offset) + prop_layout.size > buffer.size()) {
      logger->warn("Material property '{}' writes {} bytes but the shader slot is {} bytes (offset {}); skipped", prop_name, value_size, prop_layout.size, prop_layout.offset);
      continue;
    }

    std::byte* dst_ptr = buffer.data() + prop_layout.offset; // Pointer to the exact byte offset inside our buffer

    // Unpack the variant and copy the bytes
    std::visit([&](auto&& arg) {
      using T = std::decay_t<decltype(arg)>;

      if constexpr (std::is_same_v<T, AssetHandle<ImageAsset>>) {
        // Use the internal registry pointer to map the texture to an integer
        uint32_t bindless_index = bindless_texture_registry->get_index(arg);
        std::memcpy(dst_ptr, &bindless_index, sizeof(uint32_t));
      }
      else {
        // Copy float, int, glm::vec2, glm::vec3, or glm::vec4
        std::memcpy(dst_ptr, &arg, sizeof(T));
      }
    }, prop_value);
  }

  return { buffer };
}

} // mole
