#pragma once

#include <source_location>
#include <string_view>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "utils/failure.hpp"

namespace mole {

/**
 * @brief Creates a failure "<what>: HRESULT 0x........" whose origin frame is the caller's location.
 */
Failure hr_fail(HRESULT hr, std::string_view what, std::source_location loc = std::source_location::current());

/**
 * @brief Creates a failure "<what>: Win32 error <code> (<system message>)" whose origin frame is the caller's location.
 * @param error Code from GetLastError().
 */
Failure win32_fail(DWORD error, std::string_view what, std::source_location loc = std::source_location::current());

} // mole
