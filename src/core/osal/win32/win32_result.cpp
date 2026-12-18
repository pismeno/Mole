#include "osal/win32_result.hpp"

#include <cstdint>
#include <format>
#include <source_location>
#include <string_view>
#include <system_error>

#include "utils/failure.hpp"

namespace mole {

Failure hr_fail(int32_t hr, std::string_view what, std::source_location loc) {
  return mole::fail(std::format("{}: HRESULT 0x{:08X}", what, static_cast<uint32_t>(hr)), loc);
}

Failure win32_fail(uint32_t error, std::string_view what, std::source_location loc) {
  return mole::fail(std::format("{}: Win32 error {} ({})", what, error, std::system_category().message(static_cast<int>(error))), loc);
}

} // mole
