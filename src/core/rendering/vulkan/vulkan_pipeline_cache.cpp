#include "rendering/vulkan/vulkan_pipeline_cache.hpp"

#include <cassert>
#include <functional>
#include <memory>
#include <utility>

#include <vulkan/vulkan_raii.hpp>

#include "rendering/vulkan/combined_shader_key.hpp"
#include "rendering/vulkan/vulkan_context.hpp"
#include "rendering/vulkan/vulkan_material_handler.hpp"
#include "rendering/vulkan/vulkan_pipeline.hpp"
#include "rendering/vulkan/vulkan_result.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

VulkanPipelineCache::VulkanPipelineCache(VulkanContext* vk_context, VulkanMaterialHandler* material_handler, vk::raii::DescriptorSetLayout* descriptor_set_layout) :
  descriptor_set_layout(descriptor_set_layout),
  vk_context(vk_context),
  material_handler(material_handler) {}

VulkanPipelineCache::~VulkanPipelineCache() = default;

Result<std::reference_wrapper<VulkanPipeline>> VulkanPipelineCache::get(const AssetHandle<VertexShaderAsset>& vert, const AssetHandle<FragmentShaderAsset>& frag, vk::Format color_format) {
  PipelineKey key{
    .shader_key = CombinedShaderKey{
      vert.get_packed_id(),
      frag.get_packed_id()
    },
    .color_format = static_cast<uint32_t>(color_format)
  };
  PipelineShadersVersion current_version{vert.get_version(), frag.get_version()};
  auto it_pipelines = pipelines.find(key);
  if (it_pipelines != pipelines.end()) {
    auto it_versions = pipeline_shaders_versions.find(key);
    assert(it_versions != pipeline_shaders_versions.end() && "The version of the shaders should be containted along with the pipeline itself");

    PipelineShadersVersion& pipeline_version = it_versions->second;
    if (pipeline_version == current_version) {
      return std::ref(*it_pipelines->second);
    }
  }

  VulkanPipelineOptions create_options{
    .color_format = color_format,
    .vk_context = *vk_context,
    .material_handler = *material_handler,
    .descriptor_set_layout = *descriptor_set_layout,
    .vert_shader = vert,
    .frag_shader = frag
  };

  MOLE_TRY_ASSIGN(std::unique_ptr<VulkanPipeline> pipeline, VulkanPipeline::create(create_options));

  // If replacing an existing pipeline, ensure GPU has finished executing any in-flight command buffers referencing the old pipeline before it is destroyed.
  if (it_pipelines != pipelines.end()) {
    vk::Result vkr_wait_idle = vk_context->get_logical_device().waitIdle();
    if (vkr_wait_idle != vk::Result::eSuccess) {
      return vk_fail(vkr_wait_idle, "Failed to wait for device idle before replacing a pipeline");
    }
  }

  std::unique_ptr<VulkanPipeline>& stored = pipelines[key];
  stored = std::move(pipeline);
  pipeline_shaders_versions[key] = current_version;

  return std::ref(*stored);

}

} // mole
