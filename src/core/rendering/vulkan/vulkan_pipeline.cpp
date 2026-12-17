#include "rendering/vulkan/vulkan_pipeline.hpp"

#include <array>
#include <concepts>
#include <memory>
#include <utility>
#include <vector>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_raii.hpp>

#include "rendering/vulkan/vulkan_context.hpp"
#include "rendering/vulkan/vulkan_material_handler.hpp"
#include "rendering/vulkan/vulkan_result.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

template <std::derived_from<ShaderAsset> TShader>
Result<std::unique_ptr<vk::raii::ShaderModule>> load_shader_module(const AssetHandle<TShader>& shader_handle, const VulkanContext& vk_context) {
  vk::ShaderModuleCreateInfo create_info{
    .codeSize = shader_handle->data.size(),
    .pCode = shader_handle->as_32bit_words()
  };

  auto vkr_create_shader_module = vk_context.get_logical_device().createShaderModule(create_info);
  if (vkr_create_shader_module.result != vk::Result::eSuccess) {
    return vk_fail(vkr_create_shader_module.result, "Failed to create Vulkan shader module");
  }

  return std::make_unique<vk::raii::ShaderModule>(std::move(vkr_create_shader_module.value));
}

} // namespace

Result<std::unique_ptr<VulkanPipeline>> VulkanPipeline::create(const VulkanPipelineOptions& options) {
  std::unique_ptr<VulkanPipeline> pipeline(new VulkanPipeline());

  MOLE_TRY_ASSIGN(std::unique_ptr<vk::raii::ShaderModule> vert_shader_module, load_shader_module(options.vert_shader, options.vk_context));
  MOLE_TRY_ASSIGN(std::unique_ptr<vk::raii::ShaderModule> frag_shader_module, load_shader_module(options.frag_shader, options.vk_context));

  vk::PipelineShaderStageCreateInfo vert_shader_stage_info{
    .stage = vk::ShaderStageFlagBits::eVertex,
    .module = **vert_shader_module,
    .pName = "main"
  };

  vk::PipelineShaderStageCreateInfo frag_shader_stage_info{
    .stage = vk::ShaderStageFlagBits::eFragment,
    .module = **frag_shader_module,
    .pName = "main"
  };

  std::array<vk::PipelineShaderStageCreateInfo, 2> shader_stages = {
    vert_shader_stage_info,
    frag_shader_stage_info
  };

  std::vector<vk::DynamicState> dynamic_states = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};

  vk::PipelineDynamicStateCreateInfo dynamic_state{
    .dynamicStateCount = static_cast<uint32_t>(dynamic_states.size()),
    .pDynamicStates = dynamic_states.data()
  };

  // Quads are generated in the vertex shader, so there is no vertex input
  vk::PipelineVertexInputStateCreateInfo vertex_input_info{
    .vertexBindingDescriptionCount = 0,
    .pVertexBindingDescriptions = nullptr,
    .vertexAttributeDescriptionCount = 0,
    .pVertexAttributeDescriptions = nullptr
  };

  vk::PipelineInputAssemblyStateCreateInfo input_assembly{
    .topology = vk::PrimitiveTopology::eTriangleList
  };

  // Viewport and scissor are dynamic state, set per pass from the target extent
  vk::PipelineViewportStateCreateInfo viewport_state{
    .viewportCount = 1,
    .pViewports = nullptr,
    .scissorCount = 1,
    .pScissors = nullptr
  };

  vk::PipelineRasterizationStateCreateInfo rasterizer{
    .depthClampEnable = vk::False,
    .rasterizerDiscardEnable = vk::False,
    .polygonMode = vk::PolygonMode::eFill,
    .cullMode = vk::CullModeFlagBits::eNone,
    .frontFace = vk::FrontFace::eClockwise,
    .depthBiasEnable = vk::False,
    .lineWidth = 1.0f
  };

  vk::PipelineMultisampleStateCreateInfo multisampling{
    .rasterizationSamples = vk::SampleCountFlagBits::e1,
    .sampleShadingEnable = vk::False
  };

  // Standard alpha blending
  vk::PipelineColorBlendAttachmentState color_blend_attachment{
    .blendEnable = vk::True,
    .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
    .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
    .colorBlendOp = vk::BlendOp::eAdd,
    .srcAlphaBlendFactor = vk::BlendFactor::eOne,
    .dstAlphaBlendFactor = vk::BlendFactor::eZero,
    .alphaBlendOp = vk::BlendOp::eAdd,
    .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
  };

  vk::PipelineColorBlendStateCreateInfo color_blending{
    .logicOpEnable = vk::False,
    .logicOp = vk::LogicOp::eCopy,
    .attachmentCount = 1,
    .pAttachments = &color_blend_attachment
  };

  std::array<vk::DescriptorSetLayout, 2> set_layouts = {
    options.descriptor_set_layout,                       // Set 0: UBO
    options.material_handler.get_descriptor_set_layout() // Set 1: Bindless Textures
  };

  vk::PipelineLayoutCreateInfo pipeline_layout_info{
    .setLayoutCount = static_cast<uint32_t>(set_layouts.size()),
    .pSetLayouts = set_layouts.data()
  };

  const vk::raii::Device& logical_device = options.vk_context.get_logical_device();

  auto vkr_create_pipeline_layout = logical_device.createPipelineLayout(pipeline_layout_info);
  if (vkr_create_pipeline_layout.result != vk::Result::eSuccess) {
    return vk_fail(vkr_create_pipeline_layout.result, "Failed to create pipeline layout");
  }
  pipeline->pipeline_layout = std::move(vkr_create_pipeline_layout.value);

  vk::GraphicsPipelineCreateInfo graphics_pipeline_info{
    .stageCount = static_cast<uint32_t>(shader_stages.size()),
    .pStages = shader_stages.data(),
    .pVertexInputState = &vertex_input_info,
    .pInputAssemblyState = &input_assembly,
    .pViewportState = &viewport_state,
    .pRasterizationState = &rasterizer,
    .pMultisampleState = &multisampling,
    .pColorBlendState = &color_blending,
    .pDynamicState = &dynamic_state,
    .layout = pipeline->pipeline_layout,
    .renderPass = nullptr
  };

  vk::PipelineRenderingCreateInfo rendering_info{
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &options.color_format
  };

  vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipeline_create_info_chain = {
    graphics_pipeline_info,
    rendering_info
  };

  auto vkr_create_graphics_pipeline = logical_device.createGraphicsPipeline(nullptr, pipeline_create_info_chain.get<vk::GraphicsPipelineCreateInfo>());
  if (vkr_create_graphics_pipeline.result != vk::Result::eSuccess) {
    return vk_fail(vkr_create_graphics_pipeline.result, "Failed to create graphics pipeline");
  }
  pipeline->graphics_pipeline = std::move(vkr_create_graphics_pipeline.value);

  return std::move(pipeline);
}

const vk::raii::PipelineLayout& VulkanPipeline::get_layout() const { return pipeline_layout; }

const vk::raii::Pipeline& VulkanPipeline::get_pipeline() const { return graphics_pipeline; }

void VulkanPipeline::bind(const vk::raii::CommandBuffer& command_buffer) const {
  command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphics_pipeline);
}

} // mole
