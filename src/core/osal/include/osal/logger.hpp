#pragma once

#include <atomic>
#include <chrono>
#include <format>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "osal/ilog_sink.hpp"

namespace mole {

class Failure;

/**
 * @brief Thread-safe logger that fans records out to its sinks.
 *
 * Sinks are called in insertion order with an internal lock held, so they need not be thread-safe.
 */
class Logger {
public:
  Logger() = default;

  /** @brief Flushes all sinks. */
  ~Logger();

  /** @brief Takes ownership of a sink. Records are delivered to sinks in the order they were added. */
  void add_sink(std::unique_ptr<ILogSink> sink);

  /** @brief Drops records below @p level. Defaults to ELogLevel::Trace (everything). */
  void set_min_level(ELogLevel level);

  /** @brief Whether records of @p level pass the minimum level filter. */
  [[nodiscard]] bool is_enabled(ELogLevel level) const;

  /** @brief Logs an already formatted message, stamped with the current time. */
  void log(ELogLevel level, std::string_view message);

  /** @brief Logs an already formatted message with an explicit timestamp. Error records also flush every sink. */
  void log(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time);

  /** @brief Logs a failure's return trace, formatted with format_failure(). Skips formatting when filtered out. */
  void log(ELogLevel level, const Failure& failure);

  /** @brief Logs "message:\n" followed by the failure's formatted return trace. Skips formatting when filtered out. */
  void log(ELogLevel level, std::string_view message, const Failure& failure);

  /**
   * @brief Formats and logs at the given level. Formatting is skipped when the level is filtered out.
   *
   * The format string is checked at compile time, so runtime strings must be passed as logger->error("{}", str).
   */
  template <class... TArgs>
  void trace(std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace */
  template <class... TArgs>
  void info(std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace */
  template <class... TArgs>
  void warn(std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace */
  template <class... TArgs>
  void error(std::format_string<TArgs...> fmt, TArgs&&... args);

  /**
   * @brief Formats a message and logs it followed by the failure's return trace, like
   * log(level, message, failure). Formatting is skipped when the level is filtered out. Runtime strings must be passed
   * as "{}".
   */
  template <class... TArgs>
  void trace(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace(const Failure&, std::format_string<TArgs...>, TArgs&&...) */
  template <class... TArgs>
  void info(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace(const Failure&, std::format_string<TArgs...>, TArgs&&...) */
  template <class... TArgs>
  void warn(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args);

  /** @copydoc trace(const Failure&, std::format_string<TArgs...>, TArgs&&...) */
  template <class... TArgs>
  void error(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args);

private:
  template <class... TArgs>
  void log_format(ELogLevel level, std::format_string<TArgs...> fmt, TArgs&&... args);

  template <class... TArgs>
  void log_failure(ELogLevel level, const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args);

  std::mutex mutex;
  std::vector<std::unique_ptr<ILogSink>> sinks;
  std::atomic<ELogLevel> min_level = ELogLevel::Trace;
};

template <class... TArgs>
void Logger::trace(std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_format(ELogLevel::Trace, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::info(std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_format(ELogLevel::Info, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::warn(std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_format(ELogLevel::Warn, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::error(std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_format(ELogLevel::Error, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::log_format(ELogLevel level, std::format_string<TArgs...> fmt, TArgs&&... args) {
  if (!is_enabled(level)) {
    return;
  }
  log(level, std::format(fmt, std::forward<TArgs>(args)...));
}

template <class... TArgs>
void Logger::trace(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_failure(ELogLevel::Trace, failure, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::info(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_failure(ELogLevel::Info, failure, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::warn(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_failure(ELogLevel::Warn, failure, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::error(const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args) {
  log_failure(ELogLevel::Error, failure, fmt, std::forward<TArgs>(args)...);
}

template <class... TArgs>
void Logger::log_failure(ELogLevel level, const Failure& failure, std::format_string<TArgs...> fmt, TArgs&&... args) {
  if (!is_enabled(level)) {
    return;
  }
  log(level, std::format(fmt, std::forward<TArgs>(args)...), failure);
}

} // mole
