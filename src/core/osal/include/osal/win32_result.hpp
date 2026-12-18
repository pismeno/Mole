#pragma once

#include <cstdint>
#include <source_location>
#include <string_view>

#include "utils/failure.hpp"

namespace mole {

/**
 * @brief Creates a failure "<what>: HRESULT 0x........" whose origin frame is the caller's location.
 * @param hr The failing HRESULT (32-bit on Windows, converts implicitly).
 */
Failure hr_fail(int32_t hr, std::string_view what, std::source_location loc = std::source_location::current());

/**
 * @brief Creates a failure "<what>: Win32 error <code> (<system message>)" whose origin frame is the caller's location.
 * @param error Code from GetLastError(). Read it immediately after the failing call.
 */
Failure win32_fail(uint32_t error, std::string_view what, std::source_location loc = std::source_location::current());

} // mole
