#include "utils/first_failure.hpp"

#include <utility>

namespace mole {

void FirstFailure::keep(Result<void>&& result) {
  if (!result.is_ok() && first.is_ok()) first = std::move(result);
}

bool FirstFailure::has_failure() const {
  return !first.is_ok();
}

Result<void> FirstFailure::take() && {
  return std::move(first);
}

} // mole
