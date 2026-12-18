#pragma once

#include <cstdint>
#include <memory>

#include <vulkan/vulkan_raii.hpp>

#include "utils/result.hpp"

namespace mole {

class VulkanContext {
public:
  static constexpr uint32_t PREFERRED_MAX_TEXTURES = 65536;
  static constexpr uint32_t MIN_REQUIRED_TEXTURES = 1024;
  static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

  ~VulkanContext() = default;

  [[nodiscard]] const vk::raii::Instance& get_instance() const;
  [[nodiscard]] const vk::raii::PhysicalDevice& get_physical_device() const;
  [[nodiscard]] const vk::raii::Device& get_logical_device() const;
  [[nodiscard]] const vk::raii::Queue& get_graphics_queue() const;
  [[nodiscard]] uint32_t get_graphics_queue_index() const;
  [[nodiscard]] uint32_t get_texture_capacity() const;

  static Result<std::unique_ptr<VulkanContext>> create();

private:
  explicit VulkanContext() = default;

  Result<void> create_instance();
  Result<void> pick_physical_device();
  Result<void> create_logical_device();

  [[nodiscard]] bool is_physical_device_suitable(const vk::PhysicalDevice& physical_device) const;
  [[nodiscard]] static bool supports_presentation(const vk::PhysicalDevice& physical_device, uint32_t queue_family);

  vk::raii::Context context;

  vk::raii::Instance vk_instance = nullptr;
  vk::raii::PhysicalDevice physical_device = nullptr;
  vk::raii::Device logical_device = nullptr;
  uint32_t queue_index = ~0u;
  vk::raii::Queue graphics_queue = nullptr;

  uint32_t texture_capacity = 0;
};

} // mole
