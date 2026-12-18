#include "rendering/vulkan/vulkan_result.hpp"

#include <format>
#include <source_location>
#include <string_view>

#include <vulkan/vulkan.hpp>

#include "utils/failure.hpp"

namespace mole {

Failure vk_fail(vk::Result result, std::string_view what, std::source_location loc) {
  return mole::fail(std::format("{}: {}", what, vk::to_string(result)), loc);
}

} // mole
