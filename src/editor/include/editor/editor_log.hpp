#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "osal/ilog_sink.hpp"

namespace mole {

/**
 * @brief One display line of a log record.
 *
 * Multi-line records (e.g. failure traces) are split into several lines that share the record's level and time, so
 * every line has the same height in a list.
 */
struct EditorLogLine {
  ELogLevel level;
  std::chrono::system_clock::time_point time;
  std::string text;
  bool continuation; // true for every line of a record except the first
};

/**
 * @brief Buffers log records for the editor UI, which drains them once per frame.
 *
 * Fed by EditorLogSink from the Logger. Thread-safe: push() may run on any thread, drain() on the UI thread.
 */
class EditorLog {
public:
  /** @brief Keeps at most @p max_pending undrained lines; the oldest are dropped first. */
  explicit EditorLog(size_t max_pending);

  /** @brief Splits the record into lines and queues them. Must never log. */
  void push(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time);

  /** @brief Takes all lines pushed since the last call, oldest first. Must never log. */
  [[nodiscard]] std::vector<EditorLogLine> drain();

private:
  size_t max_pending;
  std::mutex mutex;
  std::deque<EditorLogLine> pending;
};

} // mole
