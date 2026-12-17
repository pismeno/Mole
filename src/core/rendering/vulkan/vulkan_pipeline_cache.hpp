#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

#include <vulkan/vulkan_raii.hpp>

#include "rendering/vulkan/combined_shader_key.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

class VulkanContext;
class VulkanMaterialHandler;
class VulkanPipeline;

/** @brief Private helper of VulkanRenderer: graphics pipelines per shader pair and color format, rebuilt on shader hot reload. */
class VulkanPipelineCache {
public:
  explicit VulkanPipelineCache(VulkanContext* vk_context, VulkanMaterialHandler* material_handler, vk::raii::DescriptorSetLayout* descriptor_set_layout);
  ~VulkanPipelineCache();

  /** @brief Returns the pipeline for the shader pair and color format, creating or rebuilding it when needed. */
  Result<std::reference_wrapper<VulkanPipeline>> get(const AssetHandle<VertexShaderAsset>& vert, const AssetHandle<FragmentShaderAsset>& frag, vk::Format color_format);

private:
  std::unordered_map<PipelineKey, std::unique_ptr<VulkanPipeline>, PipelineKeyHash> pipelines;
  std::unordered_map<PipelineKey, PipelineShadersVersion, PipelineKeyHash> pipeline_shaders_versions;

  vk::raii::DescriptorSetLayout* descriptor_set_layout;

  VulkanContext* vk_context;
  VulkanMaterialHandler* material_handler;
};

} // mole
