#include "utils/string_hash.hpp"

#include <cstddef>
#include <functional>
#include <string_view>

namespace mole {

size_t StringHash::operator()(std::string_view txt) const noexcept {
  return std::hash<std::string_view>{}(txt);
}

} // mole
