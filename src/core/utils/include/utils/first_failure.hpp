#pragma once

#include "utils/result.hpp"

namespace mole {

/**
 * @brief Collects the first failed Result<void> of an aggregation loop; later failures are dropped.
 *
 * Usage: `FirstFailure failures; for (...) failures.keep(do_item(...)); MOLE_TRY(std::move(failures).take());`
 */
class FirstFailure {
public:
  /** @brief Stores result if it failed and no failure is stored yet. The stored trace is left untouched. */
  void keep(Result<void>&& result);

  /** @brief Whether a failure has been stored. */
  [[nodiscard]] bool has_failure() const;

  /** @brief Moves out the stored failure, or ok() if none. Forward it with MOLE_TRY(std::move(x).take()). */
  [[nodiscard]] Result<void> take() &&;

private:
  Result<void> first;
};

} // mole
