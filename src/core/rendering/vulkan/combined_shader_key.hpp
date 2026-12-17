#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>

namespace mole {

struct CombinedShaderKey {
  uint64_t vert_id;
  uint64_t frag_id;

  bool operator==(const CombinedShaderKey& other) const = default;
  auto operator<=>(const CombinedShaderKey& other) const = default;
};

struct CombinedShaderKeyHash {
  std::size_t operator()(const CombinedShaderKey& key) const;
};

/** @brief Identifies a pipeline: the shader pair plus the color attachment format it renders into. */
struct PipelineKey {
  CombinedShaderKey shader_key;
  uint32_t color_format; // vk::Format

  bool operator==(const PipelineKey& other) const = default;
};

struct PipelineKeyHash {
  std::size_t operator()(const PipelineKey& key) const;
};

struct PipelineShadersVersion {
  uint32_t vert_version;
  uint32_t frag_version;

  bool operator==(const PipelineShadersVersion& other) const = default;
  auto operator<=>(const PipelineShadersVersion& other) const = default;
};

} // mole
