#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include <vk_mem_alloc_raii.hpp>
#include <vulkan/vulkan_raii.hpp>

#include "rendering/material_buffer_allocator.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "resources/material_types.hpp"
#include "utils/counter.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class AssetManager;
class BindlessTextureRegistry;
class Logger;
class MaterialPacker;
class MaterialPool;
class MaterialShaderLayoutRegistry;
class VulkanContext;
class VulkanMemoryAllocator;
struct RenderingContext;

class VulkanMaterialHandler {
public:
  static inline constexpr size_t MATERIAL_BUFFER_SIZE = 128 * 1000;
  static inline constexpr size_t MAX_MATERIAL_SIZE = 128;
  static inline constexpr uint64_t FREE_MATERIAL_AFTER_FRAMES = 300;

  ~VulkanMaterialHandler() = default;

  Result<void> update_texture_buffer();
  /**
   * @brief Uploads/updates the given materials and pending textures. Per-material problems are logged and skipped;
   * only Vulkan failures are returned.
   */
  Result<void> prepare_materials(std::vector<MaterialID> material_ids);
  /**
   * @brief Frees the GPU copies of materials unused for FREE_MATERIAL_AFTER_FRAMES, then the textures nothing references
   * anymore. Only Vulkan failures are returned.
   */
  Result<void> free_unused_materials();

  [[nodiscard]] const vk::raii::DescriptorSetLayout& get_descriptor_set_layout() const;
  [[nodiscard]] const vk::raii::DescriptorSet& get_descriptor_set() const;
  [[nodiscard]] Result<uint32_t> get_material_index(const MaterialID& material_id) const;

  static Result<std::unique_ptr<VulkanMaterialHandler>> create(VulkanContext* vk_context, VulkanMemoryAllocator* memory_allocator, Counter* frames_rendered, const RenderingContext& context);

private:
  explicit VulkanMaterialHandler(VulkanContext* vk_context, VulkanMemoryAllocator* memory_allocator, Counter* frames_rendered, const RenderingContext& context);

  struct GpuTexture {
    UUID asset_uuid;
    vma::raii::Image image = nullptr;
    vk::raii::ImageView view = nullptr;
    uint32_t version = 0;
  };

  struct GpuMaterial {
    uint32_t byte_offset;
    uint32_t byte_size;
    uint32_t shader_index;
    uint64_t last_used_on_frame;
    uint32_t version;
    uint32_t vert_shader_version;
    uint32_t frag_shader_version;
    std::vector<uint64_t> texture_ids;
  };

  Result<void> create_descriptor_set_layouts();
  Result<void> create_descriptor_pool();
  Result<void> create_descriptor_set();
  Result<void> create_default_sampler();
  Result<void> create_command_pool();
  Result<void> create_material_buffer();

  /// Allocates a primary command buffer from command_pool and begins it with eOneTimeSubmit.
  Result<vk::raii::CommandBuffer> allocate_upload_command_buffer();
  /// Creates a 2D optimal tiled image via VMA with dedicated allocation.
  Result<vma::raii::Image> create_texture_image(const AssetHandle<ImageAsset>& asset);
  /// Creates a standard 2D color aspect image view for the uploaded texture.
  Result<vk::raii::ImageView> create_texture_image_view(vk::Image image);

  struct TextureUploadPayload {
    uint32_t slot;
    AssetHandle<ImageAsset> asset;
  };

  Result<void> upload_textures_to_gpu(const std::vector<TextureUploadPayload>& uploads);
  Result<void> make_texture_versions_current();

  Result<void> upload_material(const MaterialID& material_id);
  Result<void> update_material(const MaterialID& material_id);

  void add_texture_reference(uint64_t texture_id);
  void remove_texture_reference(uint64_t texture_id);

  void free_material(const MaterialID& material_id);
  /**
   * @brief Waits for the GPU once, then destroys every released texture that wasn't referenced again, points its slot
   * at the default texture, and returns the slot to the registry.
   */
  Result<void> free_released_textures();

  vk::raii::DescriptorSetLayout descriptor_set_layout = nullptr;
  vk::raii::DescriptorPool descriptor_pool = nullptr;
  vk::raii::DescriptorSet descriptor_set = nullptr;

  vma::raii::Buffer material_buffer = nullptr;
  void* material_buffer_mapped = nullptr;

  vk::raii::Sampler default_sampler = nullptr;
  vk::raii::CommandPool command_pool = nullptr;

  // Keeps textures alive; indexed by their bindless slot index
  std::vector<GpuTexture> allocated_textures;
  std::unordered_map<uint64_t, uint32_t> texture_ref_counts;
  // Textures whose last reference was dropped; freed in free_released_textures once the GPU is idle
  std::vector<uint64_t> released_textures;

  std::unordered_map<MaterialID, GpuMaterial> allocated_materials;
  MaterialBufferAllocator material_allocator{MATERIAL_BUFFER_SIZE};

  Counter* frames_rendered;

  VulkanContext* vk_context;
  VulkanMemoryAllocator* memory_allocator;
  BindlessTextureRegistry* bindless_texture_registry;
  MaterialShaderLayoutRegistry* material_shader_layout_registry;
  MaterialPacker* material_packer;
  MaterialPool* material_pool;
  AssetManager* asset_manager;
  Logger* logger;
};

} // mole
