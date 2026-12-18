#include "rendering/vulkan/combined_shader_key.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace mole {

std::size_t CombinedShaderKeyHash::operator()(const CombinedShaderKey& key) const {
  return std::hash<uint64_t>()(key.vert_id) ^ (std::hash<uint64_t>()(key.frag_id) << 1);
}

std::size_t PipelineKeyHash::operator()(const PipelineKey& key) const {
  return CombinedShaderKeyHash()(key.shader_key) ^ (std::hash<uint32_t>()(key.color_format) << 2);
}

} // mole
