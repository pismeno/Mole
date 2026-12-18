#include "rendering/vulkan/vulkan_material_handler.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <vk_mem_alloc_raii.hpp>
#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_raii.hpp>

#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "rendering/bindless_texture_registry.hpp"
#include "rendering/material_packer.hpp"
#include "rendering/material_shader_layout.hpp"
#include "rendering/material_shader_layout_registry.hpp"
#include "rendering/packed_material.hpp"
#include "rendering/rendering_context.hpp"
#include "rendering/vulkan/vulkan_context.hpp"
#include "rendering/vulkan/vulkan_memory_allocator.hpp"
#include "rendering/vulkan/vulkan_result.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/material_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/counter.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

VulkanMaterialHandler::VulkanMaterialHandler(VulkanContext* vk_context, VulkanMemoryAllocator* memory_allocator, Counter* frames_rendered, const RenderingContext& context) :
  frames_rendered(frames_rendered),
  vk_context(vk_context),
  memory_allocator(memory_allocator),
  bindless_texture_registry(context.bindless_texture_registry),
  material_shader_layout_registry(context.material_shader_layout_registry),
  material_packer(context.material_packer),
  material_pool(context.resources_context->material_pool),
  asset_manager(context.resources_context->asset_manager),
  logger(context.resources_context->os_context->logger) {}

Result<std::unique_ptr<VulkanMaterialHandler>> VulkanMaterialHandler::create(VulkanContext* vk_context, VulkanMemoryAllocator* memory_allocator, Counter* frames_rendered, const RenderingContext& context) {
  std::unique_ptr<VulkanMaterialHandler> handler(new VulkanMaterialHandler(vk_context, memory_allocator, frames_rendered, context));

  MOLE_TRY(handler->create_descriptor_set_layouts());
  MOLE_TRY(handler->create_descriptor_pool());
  MOLE_TRY(handler->create_descriptor_set());
  MOLE_TRY(handler->create_default_sampler());
  MOLE_TRY(handler->create_command_pool());
  MOLE_TRY(handler->create_material_buffer());

  // Unset texture slots of a packed material read the reserved index, so it must always hold a live texture. A null
  // handle resolves to ImageAsset::FALLBACK, with a nil UUID and version 0, so make_texture_versions_current never
  // replaces it, and no texture ID maps to the slot, so free_released_textures never frees it.
  std::vector<TextureUploadPayload> default_texture_upload;
  default_texture_upload.push_back(TextureUploadPayload{
    .slot = BindlessTextureRegistry::DEFAULT_TEXTURE_INDEX,
    .asset = AssetHandle<ImageAsset>{}
  });
  MOLE_TRY(handler->upload_textures_to_gpu(default_texture_upload), "default texture");

  return std::move(handler);
}

const vk::raii::DescriptorSetLayout& VulkanMaterialHandler::get_descriptor_set_layout() const { return descriptor_set_layout; }

const vk::raii::DescriptorSet& VulkanMaterialHandler::get_descriptor_set() const { return descriptor_set; }

Result<void> VulkanMaterialHandler::create_descriptor_set_layouts() {
  // Binding 0: Bindless Textures
  vk::DescriptorSetLayoutBinding tex_binding{
    .binding = 0,
    .descriptorType = vk::DescriptorType::eCombinedImageSampler,
    .descriptorCount = vk_context->get_texture_capacity(),
    .stageFlags = vk::ShaderStageFlagBits::eFragment
  };

  // Binding 1: Material SSBO
  vk::DescriptorSetLayoutBinding mat_binding{
    .binding = 1,
    .descriptorType = vk::DescriptorType::eStorageBuffer,
    .descriptorCount = 1,
    .stageFlags = vk::ShaderStageFlagBits::eFragment
  };

  std::array<vk::DescriptorSetLayoutBinding, 2> bindings = {
    tex_binding,
    mat_binding
  };

  // Bindless flags for the textures, standard flags (0) for the SSBO
  std::array<vk::DescriptorBindingFlags, 2> binding_flags = {
    vk::DescriptorBindingFlagBits::eUpdateAfterBind | vk::DescriptorBindingFlagBits::ePartiallyBound,
    vk::DescriptorBindingFlags{}
  };

  vk::DescriptorSetLayoutBindingFlagsCreateInfo binding_flags_info{
    .bindingCount = static_cast<uint32_t>(binding_flags.size()),
    .pBindingFlags = binding_flags.data()
  };

  vk::DescriptorSetLayoutCreateInfo create_info{
    .pNext = &binding_flags_info,
    .flags = vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool,
    .bindingCount = static_cast<uint32_t>(bindings.size()),
    .pBindings = bindings.data()
  };

  auto vkr_create = vk_context->get_logical_device().createDescriptorSetLayout(create_info);
  if (vkr_create.result != vk::Result::eSuccess) return vk_fail(vkr_create.result, "Failed to create descriptor set layout");

  descriptor_set_layout = std::move(vkr_create.value);
  return mole::ok();
}

Result<void> VulkanMaterialHandler::create_descriptor_pool() {
  std::array<vk::DescriptorPoolSize, 2> pool_sizes = {
    vk::DescriptorPoolSize{
      .type = vk::DescriptorType::eCombinedImageSampler,
      .descriptorCount = vk_context->get_texture_capacity()
    },
    vk::DescriptorPoolSize{
      .type = vk::DescriptorType::eStorageBuffer,
      .descriptorCount = 1
    }
  };

  vk::DescriptorPoolCreateInfo create_info{
    .flags = vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind | vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
    .maxSets = pool_sizes.size(),
    .poolSizeCount = static_cast<uint32_t>(pool_sizes.size()),
    .pPoolSizes = pool_sizes.data()
  };

  auto vkr_create = vk_context->get_logical_device().createDescriptorPool(create_info);
  if (vkr_create.result != vk::Result::eSuccess) {
    return vk_fail(vkr_create.result, "Failed to create descriptor pool");
  }
  descriptor_pool = std::move(vkr_create.value);
  return mole::ok();
}

Result<void> VulkanMaterialHandler::create_descriptor_set() {
  vk::DescriptorSetLayout raw_layout = *descriptor_set_layout;

  vk::DescriptorSetAllocateInfo alloc_info{
    .descriptorPool = *descriptor_pool,
    .descriptorSetCount = 1,
    .pSetLayouts = &raw_layout
  };

  auto vkr_create = vk_context->get_logical_device().allocateDescriptorSets(alloc_info);
  if (vkr_create.result != vk::Result::eSuccess) return vk_fail(vkr_create.result, "Failed to allocate descriptor set");

  descriptor_set = std::move(vkr_create.value[0]);
  return mole::ok();
}

Result<void> VulkanMaterialHandler::create_default_sampler() {
  vk::SamplerCreateInfo sampler_info{
    .magFilter = vk::Filter::eLinear,
    .minFilter = vk::Filter::eLinear,
    .mipmapMode = vk::SamplerMipmapMode::eLinear,
    .addressModeU = vk::SamplerAddressMode::eRepeat,
    .addressModeV = vk::SamplerAddressMode::eRepeat,
    .addressModeW = vk::SamplerAddressMode::eRepeat,
    .maxAnisotropy = 1.0f,
    .borderColor = vk::BorderColor::eIntOpaqueBlack
  };

  auto vkr_sampler = vk_context->get_logical_device().createSampler(sampler_info);
  if (vkr_sampler.result != vk::Result::eSuccess) {
    return vk_fail(vkr_sampler.result, "Failed to create default sampler");
  }
  default_sampler = std::move(vkr_sampler.value);
  return mole::ok();
}

Result<void> VulkanMaterialHandler::create_command_pool() {
  vk::CommandPoolCreateInfo pool_info{
    .flags = vk::CommandPoolCreateFlagBits::eTransient,
    .queueFamilyIndex = vk_context->get_graphics_queue_index()
  };

  auto vkr_pool = vk_context->get_logical_device().createCommandPool(pool_info);
  if (vkr_pool.result != vk::Result::eSuccess) {
    return vk_fail(vkr_pool.result, "Failed to create transient command pool for texture uploads");
  }
  command_pool = std::move(vkr_pool.value);
  return mole::ok();
}

Result<void> VulkanMaterialHandler::create_material_buffer() {
  size_t total_buffer_size = MATERIAL_BUFFER_SIZE;

  MOLE_TRY_ASSIGN(material_buffer, memory_allocator->create_buffer(vk::BufferUsageFlagBits::eStorageBuffer, total_buffer_size));
  material_buffer_mapped = material_buffer.getAllocation().getInfo().pMappedData;

  // Link this buffer to binding 1 of the descriptor set
  vk::DescriptorBufferInfo buffer_info{
    .buffer = *material_buffer,
    .offset = 0,
    .range = total_buffer_size
  };

  vk::WriteDescriptorSet write_desc{
    .dstSet = *descriptor_set,
    .dstBinding = 1, // Matches the shader
    .dstArrayElement = 0,
    .descriptorCount = 1,
    .descriptorType = vk::DescriptorType::eStorageBuffer,
    .pBufferInfo = &buffer_info
  };

  vk_context->get_logical_device().updateDescriptorSets(write_desc, nullptr);

  return mole::ok();
}

Result<void> VulkanMaterialHandler::upload_textures_to_gpu(const std::vector<TextureUploadPayload>& uploads) {
  if (uploads.empty()) {
    return mole::ok();
  }

  // 1. Compute offsets and total staging allocation size
  size_t total_staging_bytes = 0;
  std::vector<size_t> staging_offsets;
  staging_offsets.reserve(uploads.size());

  uint32_t max_slot = allocated_textures.empty() ? 0 : static_cast<uint32_t>(allocated_textures.size() - 1);
  for (const auto& req : uploads) {
    staging_offsets.push_back(total_staging_bytes);
    total_staging_bytes += req.asset->pixel_data.size();
    max_slot = std::max(max_slot, req.slot);
  }

  // 2. Stage pixel data
  MOLE_TRY_ASSIGN(vma::raii::Buffer staging_buffer, memory_allocator->create_buffer(vk::BufferUsageFlagBits::eTransferSrc, total_staging_bytes));

  uint8_t* staging_mapped = static_cast<uint8_t*>(staging_buffer.getAllocation().getInfo().pMappedData);
  for (size_t i = 0; i < uploads.size(); ++i) {
    std::memcpy(staging_mapped + staging_offsets[i], uploads[i].asset->pixel_data.data(), uploads[i].asset->pixel_data.size());
  }

  // 3. Allocate and begin one-time command buffer
  MOLE_TRY_ASSIGN(vk::raii::CommandBuffer cmd_buffer, allocate_upload_command_buffer());

  // 4. Create GPU resources, prep barriers, and record transfers
  std::vector<vk::ImageMemoryBarrier2> pre_copy_barriers;
  std::vector<vk::ImageMemoryBarrier2> post_copy_barriers;
  std::vector<vk::DescriptorImageInfo> descriptor_image_infos;
  std::vector<vk::WriteDescriptorSet> descriptor_writes;
  // Index-aligned with uploads. They replace the old textures only once the GPU is idle, because earlier frames may
  // still sample the old images, and a failure before that leaves the old textures and descriptors untouched.
  std::vector<GpuTexture> new_textures;

  pre_copy_barriers.reserve(uploads.size());
  post_copy_barriers.reserve(uploads.size());
  descriptor_image_infos.reserve(uploads.size());
  descriptor_writes.reserve(uploads.size());
  new_textures.reserve(uploads.size());

  for (size_t i = 0; i < uploads.size(); ++i) {
    const auto& asset = uploads[i].asset;
    uint32_t slot = uploads[i].slot;

    MOLE_TRY_ASSIGN(vma::raii::Image gpu_image, create_texture_image(asset), "texture slot {}", slot);
    MOLE_TRY_ASSIGN(vk::raii::ImageView gpu_view, create_texture_image_view(*gpu_image), "texture slot {}", slot);

    pre_copy_barriers.push_back(vk::ImageMemoryBarrier2{
      .srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe,
      .srcAccessMask = {},
      .dstStageMask = vk::PipelineStageFlagBits2::eTransfer,
      .dstAccessMask = vk::AccessFlagBits2::eTransferWrite,
      .oldLayout = vk::ImageLayout::eUndefined,
      .newLayout = vk::ImageLayout::eTransferDstOptimal,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = *gpu_image,
      .subresourceRange = {
        .aspectMask = vk::ImageAspectFlagBits::eColor,
        .levelCount = 1,
        .layerCount = 1
      }
    });

    post_copy_barriers.push_back(vk::ImageMemoryBarrier2{
      .srcStageMask = vk::PipelineStageFlagBits2::eTransfer,
      .srcAccessMask = vk::AccessFlagBits2::eTransferWrite,
      .dstStageMask = vk::PipelineStageFlagBits2::eFragmentShader,
      .dstAccessMask = vk::AccessFlagBits2::eShaderRead,
      .oldLayout = vk::ImageLayout::eTransferDstOptimal,
      .newLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = *gpu_image,
      .subresourceRange = {
        .aspectMask = vk::ImageAspectFlagBits::eColor,
        .levelCount = 1,
        .layerCount = 1
      }
    });

    descriptor_image_infos.push_back(vk::DescriptorImageInfo{
      .sampler = *default_sampler,
      .imageView = *gpu_view,
      .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
    });

    descriptor_writes.push_back({
      .dstSet = *descriptor_set,
      .dstBinding = 0,
      .dstArrayElement = slot,
      .descriptorCount = 1,
      .descriptorType = vk::DescriptorType::eCombinedImageSampler,
      .pImageInfo = &descriptor_image_infos.back()
    });

    new_textures.push_back(GpuTexture{
      .asset_uuid = asset.get_uuid(),
      .image = std::move(gpu_image),
      .view = std::move(gpu_view),
      .version = asset_manager->get_version(asset.get_uuid())
    });
  }

  // 5. Batch-record barriers and copies
  cmd_buffer.pipelineBarrier2(vk::DependencyInfo{
    .imageMemoryBarrierCount = static_cast<uint32_t>(pre_copy_barriers.size()),
    .pImageMemoryBarriers = pre_copy_barriers.data()
  });

  for (size_t i = 0; i < uploads.size(); ++i) {
    vk::BufferImageCopy copy_region{
      .bufferOffset = staging_offsets[i],
      .imageSubresource = {
        .aspectMask = vk::ImageAspectFlagBits::eColor,
        .layerCount = 1
      },
      .imageExtent = {static_cast<uint32_t>(uploads[i].asset->width), static_cast<uint32_t>(uploads[i].asset->height), 1}
    };
    cmd_buffer.copyBufferToImage(*staging_buffer, *new_textures[i].image, vk::ImageLayout::eTransferDstOptimal, copy_region);
  }

  cmd_buffer.pipelineBarrier2(vk::DependencyInfo{
    .imageMemoryBarrierCount = static_cast<uint32_t>(post_copy_barriers.size()),
    .pImageMemoryBarriers = post_copy_barriers.data()
  });

  // 6. Submit and wait
  vk::Result vkr_end = cmd_buffer.end();
  if (vkr_end != vk::Result::eSuccess) return vk_fail(vkr_end, "Failed to end upload command buffer");

  vk::SubmitInfo submit_info{
    .commandBufferCount = 1,
    .pCommandBuffers = &*cmd_buffer
  };
  vk::Result vkr_submit = vk_context->get_graphics_queue().submit(submit_info, nullptr);
  if (vkr_submit != vk::Result::eSuccess) {
    return vk_fail(vkr_submit, "Failed to submit texture upload command buffer");
  }
  vk::Result vkr_wait_idle = vk_context->get_graphics_queue().waitIdle();
  if (vkr_wait_idle != vk::Result::eSuccess) {
    return vk_fail(vkr_wait_idle, "Failed to wait for texture upload to finish");
  }

  // 7. Write descriptors, then replace the old textures (destroying them) now that no frame can use them anymore
  vk_context->get_logical_device().updateDescriptorSets(descriptor_writes, nullptr);

  if (allocated_textures.size() <= max_slot) {
    allocated_textures.resize(max_slot + 1);
  }
  for (size_t i = 0; i < uploads.size(); ++i) {
    allocated_textures[uploads[i].slot] = std::move(new_textures[i]);
  }

  return mole::ok();
}

Result<void> VulkanMaterialHandler::update_texture_buffer() {
  MOLE_TRY(make_texture_versions_current());

  std::vector<AssetHandle<ImageAsset>> pending = bindless_texture_registry->get_pending_texture_uploads();
  if (pending.empty()) {
    return mole::ok();
  }

  std::vector<TextureUploadPayload> uploads;
  uploads.reserve(pending.size());
  for (const auto& asset : pending) {
    uploads.push_back(TextureUploadPayload{
      .slot = bindless_texture_registry->get_index(asset),
      .asset = asset
    });
  }

  MOLE_TRY(upload_textures_to_gpu(uploads));
  bindless_texture_registry->clear_pending_texture_uploads();
  return mole::ok();
}

Result<void> VulkanMaterialHandler::make_texture_versions_current() {
  std::vector<TextureUploadPayload> outdated_textures;

  for (uint32_t slot = 0; slot < allocated_textures.size(); ++slot) {
    const GpuTexture& gpu_texture = allocated_textures[slot];

    uint32_t current_asset_version = asset_manager->get_version(gpu_texture.asset_uuid);

    if (gpu_texture.version != current_asset_version) {
      auto r_asset = asset_manager->acquire<ImageAsset>(gpu_texture.asset_uuid);
      if (!r_asset) {
        // Per-asset problem: keep the old texture on the GPU and retry next time.
        logger->error(r_asset.failure(), "VulkanMaterialHandler: failed to reload texture {}", gpu_texture.asset_uuid.to_string());
        continue;
      }

      AssetHandle<ImageAsset> asset = std::move(r_asset).value();

      outdated_textures.push_back(TextureUploadPayload{
        .slot = slot,
        .asset = std::move(asset)
      });
    }
  }

  MOLE_TRY(upload_textures_to_gpu(outdated_textures));
  return mole::ok();
}

Result<vk::raii::CommandBuffer> VulkanMaterialHandler::allocate_upload_command_buffer() {
  vk::CommandBufferAllocateInfo alloc_info{
    .commandPool = *command_pool,
    .level = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = 1
  };
  auto vkr = vk_context->get_logical_device().allocateCommandBuffers(alloc_info);
  if (vkr.result != vk::Result::eSuccess) return vk_fail(vkr.result, "Failed to allocate upload command buffer");

  vk::raii::CommandBuffer cmd = std::move(vkr.value[0]);
  vk::Result begin_result = cmd.begin(vk::CommandBufferBeginInfo{
    .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit
  });
  if (begin_result != vk::Result::eSuccess) {
    return vk_fail(begin_result, "Failed to begin upload command buffer");
  }
  return cmd;
}

Result<vma::raii::Image> VulkanMaterialHandler::create_texture_image(const AssetHandle<ImageAsset>& asset) {
  vk::ImageCreateInfo image_info{
    .imageType = vk::ImageType::e2D,
    .format = vk::Format::eR8G8B8A8Srgb,
    .extent = {static_cast<uint32_t>(asset->width), static_cast<uint32_t>(asset->height), 1},
    .mipLevels = 1,
    .arrayLayers = 1,
    .samples = vk::SampleCountFlagBits::e1,
    .tiling = vk::ImageTiling::eOptimal,
    .usage = vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
    .sharingMode = vk::SharingMode::eExclusive,
    .initialLayout = vk::ImageLayout::eUndefined
  };

  vma::AllocationCreateInfo alloc_info{
    .flags = vma::AllocationCreateFlagBits::eDedicatedMemory,
    .usage = vma::MemoryUsage::eAuto
  };

  auto vkr = memory_allocator->get_allocator().createImage(image_info, alloc_info);
  if (vkr.result != vk::Result::eSuccess) return vk_fail(vkr.result, "Failed to create GPU texture image");
  return std::move(vkr.value);
}

Result<vk::raii::ImageView> VulkanMaterialHandler::create_texture_image_view(vk::Image image) {
  vk::ImageViewCreateInfo view_info{
    .image = image,
    .viewType = vk::ImageViewType::e2D,
    .format = vk::Format::eR8G8B8A8Srgb,
    .subresourceRange = {
      .aspectMask = vk::ImageAspectFlagBits::eColor,
      .levelCount = 1,
      .layerCount = 1
    }
  };
  auto vkr = vk_context->get_logical_device().createImageView(view_info);
  if (vkr.result != vk::Result::eSuccess) return vk_fail(vkr.result, "Failed to create texture image view");
  return std::move(vkr.value);
}

Result<void> VulkanMaterialHandler::prepare_materials(std::vector<MaterialID> material_ids) {
  if (material_ids.empty()) return mole::ok();

  std::vector<MaterialID> to_upload;
  to_upload.reserve(material_ids.size());
  std::vector<MaterialID> to_update;
  to_update.reserve(material_ids.size());

  for (MaterialID material_id : material_ids) {
    auto it = allocated_materials.find(material_id);
    if (it == allocated_materials.end()) {
      to_upload.push_back(material_id);
    } else {
      GpuMaterial& gpu_material = it->second;
      gpu_material.last_used_on_frame = frames_rendered->count;
      // A material whose version or shaders can't be read compares as changed; update_material then logs the failure.
      auto r_version = material_pool->get_version(material_id);
      uint32_t version = r_version ? r_version.value() : 0;
      auto r_material = material_pool->get(material_id);
      uint32_t vert_version = r_material ? r_material.value().get().vertex_shader.get_version() : 0;
      uint32_t frag_version = r_material ? r_material.value().get().fragment_shader.get_version() : 0;
      if (gpu_material.version != version || gpu_material.vert_shader_version != vert_version || gpu_material.frag_shader_version != frag_version) {
        to_update.push_back(material_id);
      }
    }
  }

  // Per-material problems (missing asset, packed data too large, ...) are logged and only affect that material.
  for (MaterialID mat_id : to_upload) {
    auto r_upload = upload_material(mat_id);
    if (!r_upload) {
      logger->error(r_upload.failure(), "VulkanMaterialHandler: skipping material {}", mat_id.id);
    }
  }

  for (MaterialID mat_id : to_update) {
    auto r_update = update_material(mat_id);
    if (!r_update) {
      logger->error(r_update.failure(), "VulkanMaterialHandler: failed to update material {}", mat_id.id);
    }
  }

  // Vulkan failures during texture uploads are fatal and returned.
  MOLE_TRY(update_texture_buffer());
  // Updates may have released textures
  MOLE_TRY(free_released_textures());

  return mole::ok();
}

Result<void> VulkanMaterialHandler::upload_material(const MaterialID& material_id) {
  std::byte* gpu_dest = static_cast<std::byte*>(material_buffer_mapped);

  MOLE_TRY_ASSIGN(uint32_t version, material_pool->get_version(material_id));
  MOLE_TRY_ASSIGN(const Material& material, material_pool->get(material_id));
  MOLE_TRY_ASSIGN(MaterialShaderLayout layout, material_shader_layout_registry->get(material.fragment_shader), "material {}", material_id.id);
  PackedMaterial packed_material = material_packer->pack(material, layout);

  if (packed_material.data.size() > MAX_MATERIAL_SIZE) {
    return mole::fail(std::format("Packed material data is too large for VulkanMaterialHandler, it exceeds {} bytes", MAX_MATERIAL_SIZE));
  }

  // A material without data (its shader reads no material block) takes no buffer range; its shader index is never read.
  uint32_t byte_size = static_cast<uint32_t>(packed_material.data.size());
  uint32_t byte_offset = 0;
  uint32_t shader_index = 0;
  if (byte_size != 0) {
    MOLE_TRY_ASSIGN(byte_offset, material_allocator.allocate(byte_size));
    shader_index = byte_offset / byte_size;
    std::memcpy(gpu_dest + byte_offset, packed_material.data.data(), packed_material.data.size());
  }

  // Texture references are taken only once nothing can fail, so a failed upload doesn't leak them
  std::vector<uint64_t> texture_ids;
  for (const auto& [name, property] : material.properties) {
    if (auto texture = std::get_if<AssetHandle<ImageAsset>>(&property)) {
      uint64_t tex_id = texture->get_packed_id();
      add_texture_reference(tex_id);
      texture_ids.push_back(tex_id);
    }
  }

  // Store slot, shader index, frame count, version, and texture references in the map!
  allocated_materials[material_id] = {
    .byte_offset = byte_offset,
    .byte_size = byte_size,
    .shader_index = shader_index,
    .last_used_on_frame = frames_rendered->count,
    .version = version,
    .vert_shader_version = material.vertex_shader.get_version(),
    .frag_shader_version = material.fragment_shader.get_version(),
    .texture_ids = std::move(texture_ids)
  };

  return mole::ok();
}

Result<void> VulkanMaterialHandler::update_material(const MaterialID& material_id) {
  std::byte* gpu_dest = static_cast<std::byte*>(material_buffer_mapped);

  auto it = allocated_materials.find(material_id);
  if (it == allocated_materials.end()) {
    return mole::fail("Material ID not found in allocated materials for update");
  }
  GpuMaterial& gpu_material = it->second;

  MOLE_TRY_ASSIGN(uint32_t version, material_pool->get_version(material_id));
  MOLE_TRY_ASSIGN(const Material& material, material_pool->get(material_id));
  MOLE_TRY_ASSIGN(MaterialShaderLayout layout, material_shader_layout_registry->get(material.fragment_shader), "material {}", material_id.id);
  PackedMaterial packed_material = material_packer->pack(material, layout);

  if (packed_material.data.size() > MAX_MATERIAL_SIZE) {
    return mole::fail(std::format("Packed material data is too large for VulkanMaterialHandler, it exceeds {} bytes", MAX_MATERIAL_SIZE));
  }

  uint32_t byte_size = static_cast<uint32_t>(packed_material.data.size());
  if (byte_size != gpu_material.byte_size) {
    // Struct size changed (e.g. shader hot reload, or a shader falling back): move to a range aligned to the new
    // size. A material without data (its shader reads no material block) takes no range.
    if (gpu_material.byte_size != 0) {
      material_allocator.free(gpu_material.byte_offset, gpu_material.byte_size);
    }
    gpu_material.byte_offset = 0;
    gpu_material.byte_size = 0;
    gpu_material.shader_index = 0;
    if (byte_size != 0) {
      auto r_offset = material_allocator.allocate(byte_size);
      if (!r_offset) {
        for (uint64_t tex_id : gpu_material.texture_ids) {
          remove_texture_reference(tex_id);
        }
        allocated_materials.erase(it);
        MOLE_TRY(std::move(r_offset), "resizing to {} bytes", byte_size);
      }
      gpu_material.byte_offset = r_offset.value();
      gpu_material.byte_size = byte_size;
    }
  }
  if (byte_size != 0) {
    gpu_material.shader_index = gpu_material.byte_offset / byte_size;
    std::memcpy(gpu_dest + gpu_material.byte_offset, packed_material.data.data(), packed_material.data.size());
  }

  // New references are taken before the old ones are dropped, so a texture both use is never released in between
  std::vector<uint64_t> new_texture_ids;
  for (const auto& [name, property] : material.properties) {
    if (auto texture = std::get_if<AssetHandle<ImageAsset>>(&property)) {
      new_texture_ids.push_back(texture->get_packed_id());
    }
  }

  for (uint64_t tex_id : new_texture_ids) {
    add_texture_reference(tex_id);
  }

  for (uint64_t old_tex_id : gpu_material.texture_ids) {
    remove_texture_reference(old_tex_id);
  }

  gpu_material.texture_ids = std::move(new_texture_ids);
  gpu_material.last_used_on_frame = frames_rendered->count;
  gpu_material.version = version;
  gpu_material.vert_shader_version = material.vertex_shader.get_version();
  gpu_material.frag_shader_version = material.fragment_shader.get_version();

  return mole::ok();
}

Result<void> VulkanMaterialHandler::free_unused_materials() {
  // When erasing from a map while iterating, you must advance the iterator safely
  for (auto it = allocated_materials.begin(); it != allocated_materials.end();) {
    if ((frames_rendered->count - it->second.last_used_on_frame) > FREE_MATERIAL_AFTER_FRAMES) {
      MaterialID id_to_free = it->first;
      it++; // Advance BEFORE freeing so the iterator isn't invalidated
      free_material(id_to_free);
    } else {
      it++;
    }
  }

  MOLE_TRY(free_released_textures());
  return mole::ok();
}

void VulkanMaterialHandler::free_material(const MaterialID& material_id) {
  auto it = allocated_materials.find(material_id);
  if (it != allocated_materials.end()) {
    for (uint64_t texture_id : it->second.texture_ids) {
      remove_texture_reference(texture_id);
    }

    if (it->second.byte_size != 0) {
      material_allocator.free(it->second.byte_offset, it->second.byte_size);
    }
    allocated_materials.erase(it);
  }
}

void VulkanMaterialHandler::add_texture_reference(uint64_t texture_id) { texture_ref_counts[texture_id]++; }

void VulkanMaterialHandler::remove_texture_reference(uint64_t texture_id) {
  auto it = texture_ref_counts.find(texture_id);
  if (it != texture_ref_counts.end()) {
    if (it->second > 0) {
      it->second--;
    }
    // If count hits zero, the texture is completely unused; in-flight frames may still sample it, so it is only queued
    if (it->second == 0) {
      released_textures.push_back(texture_id);
      texture_ref_counts.erase(it);
    }
  }
}

Result<void> VulkanMaterialHandler::free_released_textures() {
  if (released_textures.empty()) return mole::ok();

  vk::Result vkr_wait_idle = vk_context->get_logical_device().waitIdle();
  if (vkr_wait_idle != vk::Result::eSuccess) {
    return vk_fail(vkr_wait_idle, "Failed to wait for the GPU before freeing textures");
  }

  for (uint64_t texture_id : released_textures) {
    // Documented normal path: a material took a new reference after the release, so the texture stays.
    if (texture_ref_counts.contains(texture_id)) continue;

    auto r_index = bindless_texture_registry->get_existing_index(texture_id);
    // Documented normal path: a texture that never got a bindless slot (or was already freed) has nothing to free.
    if (!r_index) continue;
    uint32_t index = r_index.value();

    // Safety net: the slot samples the default texture instead of a destroyed view until it is reused
    // (a slot whose upload is still pending has no texture yet; DEFAULT_TEXTURE_INDEX is the lowest slot, so it exists)
    if (index < allocated_textures.size()) {
      vk::DescriptorImageInfo default_image_info{
        .sampler = *default_sampler,
        .imageView = *allocated_textures[BindlessTextureRegistry::DEFAULT_TEXTURE_INDEX].view,
        .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
      };
      vk::WriteDescriptorSet descriptor_write{
        .dstSet = *descriptor_set,
        .dstBinding = 0,
        .dstArrayElement = index,
        .descriptorCount = 1,
        .descriptorType = vk::DescriptorType::eCombinedImageSampler,
        .pImageInfo = &default_image_info
      };
      vk_context->get_logical_device().updateDescriptorSets(descriptor_write, nullptr);
      allocated_textures[index] = GpuTexture{};
    }

    bindless_texture_registry->free_index(texture_id);
  }
  released_textures.clear();

  return mole::ok();
}

Result<uint32_t> VulkanMaterialHandler::get_material_index(const MaterialID& material_id) const {
  auto it = allocated_materials.find(material_id);
  if (it == allocated_materials.end()) {
    return mole::fail("Material ID not found in allocated materials");
  }

  return it->second.shader_index;
}

} // mole
