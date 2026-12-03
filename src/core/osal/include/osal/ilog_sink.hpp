#pragma once

#include <chrono>
#include <cstdint>
#include <string_view>

namespace mole {

enum class ELogLevel : uint8_t {
  Trace,
  Info,
  Warn,
  Error
};

/**
 * @brief Destination for log records (console, file, editor panel, ...).
 *
 * Called by Logger with its lock held: implementations need not be thread-safe, but must never log through the
 * Logger from inside write/flush (deadlock).
 */
class ILogSink {
public:
  virtual ~ILogSink() = default;

  /**
   * @brief Writes one record. Must copy anything it keeps beyond this call.
   *
   * Called by Logger with its lock held: need not be thread-safe, but must never log through the Logger (deadlock).
   */
  virtual void write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) = 0;

  /** @brief Flushes buffered output. Called with the Logger's lock held; must never log through the Logger. */
  virtual void flush() {}
};

} // mole