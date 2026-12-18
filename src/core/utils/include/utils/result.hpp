#pragma once

#include <cassert>
#include <concepts>
#include <format>
#include <optional>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "utils/failure.hpp"

namespace mole {

/**
 * @brief A class that is to be used instead of throwing errors. If successfull it holds the passed down value,
 * otherwise it holds a Failure (error message + return trace).
 * @tparam T type of the value
 */
template <typename T>
class [[nodiscard]] Result {
public:
  Result(T value) :
    data(std::in_place_index<0>, std::move(value)) {}

  Result(Failure failure) :
    data(std::in_place_index<1>, std::move(failure)) {}

  template <typename TU>
  requires std::convertible_to<TU, T> && (!std::same_as<std::decay_t<TU>, Result<T>>)
  Result(TU&& value) :
    data(std::in_place_index<0>, T(std::forward<TU>(value))) {}

  Result(Result&& other) noexcept = default;
  Result& operator=(Result&& other) noexcept = default;

  Result(const Result&) = default;
  Result& operator=(const Result&) = default;

  // Check the index directly instead of holds_alternative
  [[nodiscard]] inline bool is_ok() const noexcept { return data.index() == 0; }
  explicit operator bool() const noexcept { return is_ok(); }

  /**
   * @brief If the result is successful, returns the value, otherwise terminates the program.
   */
  [[nodiscard]] const T& value() const & noexcept {
    assert(is_ok() && "Error: tried to access value of a Result that is failed.");
    return std::get<0>(data); // Retrieve by index
  }

  /**
   * @brief If the result is successful, returns the value, otherwise terminates the program.
   */
  [[nodiscard]] T&& value() && noexcept {
    assert(is_ok() && "Error: tried to access value of a Result that is failed.");
    return std::get<0>(std::move(data)); // Retrieve by index
  }

  /**
   * @brief If the result is failed, returns the error message, otherwise terminates the program.
   */
  [[nodiscard]] const std::string& error() const { return failure().message(); }

  /**
   * @brief If the result is failed, returns the failure with its return trace, otherwise terminates the program.
   */
  [[nodiscard]] const Failure& failure() const {
    assert(!is_ok() && "Error: tried to access error of a Result that is successful.");
    return std::get<1>(data); // Retrieve by index
  }

  /**
    * @brief Returns the contained value if successful, otherwise returns default_value.
    */
  template <typename TU>
  requires std::copy_constructible<T> && std::convertible_to<TU&&, T>
  [[nodiscard]] constexpr T value_or(TU&& default_value) const & {
    return is_ok() ? std::get<0>(data) : static_cast<T>(std::forward<TU>(default_value));
  }

  /**
    * @brief Moves the contained value if successful, otherwise returns default_value.
    */
  template <typename TU>
  requires std::move_constructible<T> && std::convertible_to<TU&&, T>
  [[nodiscard]] constexpr T value_or(TU&& default_value) && {
    return is_ok() ? std::get<0>(std::move(data)) : static_cast<T>(std::forward<TU>(default_value));
  }

private:
  Failure take_failure() && {
    assert(!is_ok() && "Error: tried to take the failure of a Result that is successful.");
    return std::get<1>(std::move(data));
  }

  template <typename TU>
  friend Failure detail::propagate(Result<TU>&& failed, std::string context, std::source_location loc);

  std::variant<T, Failure> data;
};

/**
 * @brief A specialization of Result for void.
 */
template <>
class [[nodiscard]] Result<void> {
public:
  Result() = default;
  Result(Failure failure) :
    fail_data(std::move(failure)) {}

  bool is_ok() const noexcept { return !fail_data.has_value(); }
  explicit operator bool() const noexcept { return is_ok(); }

  /**
   * @brief Returns the error message, or an empty string if the result is successful.
   */
  const std::string& error() const noexcept {
    static const std::string EMPTY;
    return fail_data ? fail_data->message() : EMPTY;
  }

  /**
   * @brief If the result is failed, returns the failure with its return trace, otherwise terminates the program.
   */
  [[nodiscard]] const Failure& failure() const {
    assert(!is_ok() && "Error: tried to access error of a Result that is successful.");
    return *fail_data;
  }

private:
  Failure take_failure() && {
    assert(!is_ok() && "Error: tried to take the failure of a Result that is successful.");
    return std::move(*fail_data);
  }

  template <typename TU>
  friend Failure detail::propagate(Result<TU>&& failed, std::string context, std::source_location loc);

  std::optional<Failure> fail_data;
};

inline Result<void> ok() { return Result<void>(); }

namespace detail {
template <typename T>
Failure propagate(Result<T>&& failed, std::string context, std::source_location loc) {
  assert(!failed.is_ok() && "Error: tried to propagate a Result that is successful.");
  Failure failure = std::move(failed).take_failure();
  failure.push_frame(loc, std::move(context));
  return failure;
}
} // detail

} // mole

#define MOLE_CONCAT_IMPL(a, b) a##b
#define MOLE_CONCAT(a, b) MOLE_CONCAT_IMPL(a, b)

#define MOLE_TRY_IMPL(tmp, expr, ...)                                                                                     \
  do {                                                                                                                    \
    auto tmp = (expr);                                                                                                    \
    if (!tmp.is_ok()) {                                                                                                   \
      return ::mole::detail::propagate(std::move(tmp), std::string(__VA_OPT__(std::format(__VA_ARGS__))), std::source_location::current()); \
    }                                                                                                                     \
  } while (0)

#define MOLE_TRY_ASSIGN_IMPL(tmp, decl, expr, ...)                                                                        \
  auto tmp = (expr);                                                                                                      \
  if (!tmp.is_ok()) {                                                                                                     \
    return ::mole::detail::propagate(std::move(tmp), std::string(__VA_OPT__(std::format(__VA_ARGS__))), std::source_location::current()); \
  }                                                                                                                       \
  decl = std::move(tmp).value()

/**
 * @brief Evaluates `expr` (a Result); on failure returns it from the enclosing function, appending a trace frame for
 * this line. Optional context: `MOLE_TRY(expr, "fmt {}", args...)`; the first extra argument is a compile-time
 * std::format string (for runtime text use `"{}", text`) and is only formatted on failure.
 * `expr` may be an existing result, e.g. `MOLE_TRY(std::move(r_x), "ctx")`, to forward after side effects.
 * Never call mole::detail::* directly.
 */
#define MOLE_TRY(expr, ...) MOLE_TRY_IMPL(MOLE_CONCAT(_mole_res_, __COUNTER__), expr __VA_OPT__(,) __VA_ARGS__)

/**
 * @brief Like MOLE_TRY, but on success moves the value into `decl` (a declaration or an existing lvalue).
 */
#define MOLE_TRY_ASSIGN(decl, expr, ...) MOLE_TRY_ASSIGN_IMPL(MOLE_CONCAT(_mole_res_, __COUNTER__), decl, expr __VA_OPT__(,) __VA_ARGS__)
