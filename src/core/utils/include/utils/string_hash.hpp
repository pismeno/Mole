#pragma once

#include <cstddef>
#include <string_view>

namespace mole {

/** @brief Transparent string hash, enabling C++20 heterogeneous lookup with std::string_view keys. */
struct StringHash {
  using is_transparent = void;

  [[nodiscard]] size_t operator()(std::string_view txt) const noexcept;
};

} // mole
