#pragma once

#include <cstdint>
#include <memory>
#include <source_location>
#include <string>
#include <vector>

namespace mole {

/**
 * @brief One hop of a failure's return trace.
 */
struct TraceFrame {
  /** @brief Source file, from std::source_location (static storage). */
  const char* file;
  /** @brief Function name, from std::source_location (static storage). */
  const char* function;
  uint32_t line;
  /** @brief Context added at this hop, empty if none was given. */
  std::string context;
};

class Failure;
template <typename T>
class Result;

/**
 * @brief Creates a failure whose origin frame is the caller's location.
 */
Failure fail(std::string message, std::source_location loc = std::source_location::current());

namespace detail {
/**
 * @brief Internal: used only by MOLE_TRY / MOLE_TRY_ASSIGN. Moves the failure out of a failed Result and appends a
 * frame for this hop. Never call it directly.
 */
template <typename T>
[[nodiscard]] Failure propagate(Result<T>&& failed, std::string context, std::source_location loc);
} // detail

/**
 * @brief Error carried by a failed Result: a message plus the return trace of every hop it passed through.
 * Can only be created by mole::fail() and extended by MOLE_TRY / MOLE_TRY_ASSIGN.
 */
class Failure {
public:
  Failure(const Failure& other);
  Failure& operator=(const Failure& other);
  Failure(Failure&& other) noexcept;
  Failure& operator=(Failure&& other) noexcept;
  ~Failure();

  /** @brief Message given to fail() at the origin. */
  [[nodiscard]] const std::string& message() const;

  /** @brief Return trace: [0] = origin (where fail() was called), back() = outermost hop. */
  [[nodiscard]] const std::vector<TraceFrame>& trace() const;

private:
  struct FailureData;

  Failure(std::string message, std::source_location loc);
  void push_frame(std::source_location loc, std::string context);

  std::unique_ptr<FailureData> data;

  friend Failure fail(std::string message, std::source_location loc);
  template <typename T>
  friend Failure detail::propagate(Result<T>&& failed, std::string context, std::source_location loc);
};

} // mole
