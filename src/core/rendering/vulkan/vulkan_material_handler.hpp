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
class MaterialPool;
class PackedMaterialCache;
class VulkanContext;
class VulkanMemoryAllocator;
struct RenderingContext;

class VulkanMaterialHandler {
public:
  static inline constexpr size_t MATERIAL_BUFFER_SIZE = 128 * 1000;
  static inline constexpr size_t MAX_MATERIAL_SIZE = 128;
  static inline constexpr uint64_t FREE_MATERIAL_AFTER_FRAMES = 144 * 60;

  ~VulkanMaterialHandler() = default;

  Result<void> update_texture_buffer();
  /**
   * @brief Uploads/updates the given materials and pending textures. Per-material problems are logged and skipped;
   * only Vulkan failures are returned.
   */
  Result<void> prepare_materials(std::vector<MaterialID> material_ids);
  void free_unused_materials();

  inline const vk::raii::DescriptorSetLayout& get_descriptor_set_layout() const { return descriptor_set_layout; }
  inline const vk::raii::DescriptorSet& get_descriptor_set() const { return descriptor_set; }
  Result<uint32_t> get_material_index(const MaterialID& material_id) const;

  static Result<std::unique_ptr<VulkanMaterialHandler>> create(const VulkanContext& vk_context,
                                                               VulkanMemoryAllocator& memory_allocator,
                                                               const Counter& frame_counter,
                                                               const RenderingContext& context);

private:
  explicit VulkanMaterialHandler(const VulkanContext& vk_context, const VulkanMemoryAllocator& memory_allocator,
                                 const Counter& frames_rendered, const RenderingContext& context);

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
  void free_texture(uint64_t texture_id);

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

  std::unordered_map<MaterialID, GpuMaterial> allocated_materials;
  MaterialBufferAllocator material_allocator;

  const Counter& frames_rendered;
  const VulkanContext& vk_context;
  const VulkanMemoryAllocator& memory_allocator;
  BindlessTextureRegistry* bindless_texture_registry;
  MaterialPool* material_pool;
  AssetManager* asset_manager;
  PackedMaterialCache* packed_material_cache;
  Logger* logger;
};

} // namespace mole
