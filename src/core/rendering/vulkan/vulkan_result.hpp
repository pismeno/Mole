#pragma once

#include <source_location>
#include <string_view>

#include <vulkan/vulkan.hpp>

#include "utils/failure.hpp"

namespace mole {

/**
 * @brief Creates a failure "<what>: <vk::Result name>" whose origin frame is the caller's location.
 */
Failure vk_fail(vk::Result result, std::string_view what, std::source_location loc = std::source_location::current());

} // mole
