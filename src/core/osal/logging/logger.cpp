#include "osal/logger.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "osal/ilog_sink.hpp"
#include "utils/failure_format.hpp"

namespace mole {

Logger::~Logger() {
  std::lock_guard lock(mutex);
  for (const auto& sink : sinks) {
    sink->flush();
  }
}

void Logger::add_sink(std::unique_ptr<ILogSink> sink) {
  std::lock_guard lock(mutex);
  sinks.push_back(std::move(sink));
}

void Logger::set_min_level(ELogLevel level) {
  min_level.store(level, std::memory_order_relaxed);
}

bool Logger::is_enabled(ELogLevel level) const {
  using Underlying = std::underlying_type_t<ELogLevel>;
  return static_cast<Underlying>(level) >= static_cast<Underlying>(min_level.load(std::memory_order_relaxed));
}

void Logger::log(ELogLevel level, std::string_view message) {
  log(level, message, std::chrono::system_clock::now());
}

void Logger::log(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) {
  if (!is_enabled(level)) {
    return;
  }

  std::lock_guard lock(mutex);
  for (const auto& sink : sinks) {
    sink->write(level, message, time);
  }

  if (level == ELogLevel::Error) {
    for (const auto& sink : sinks) {
      sink->flush();
    }
  }
}

void Logger::log(ELogLevel level, const Failure& failure) {
  if (!is_enabled(level)) {
    return;
  }
  log(level, format_failure(failure));
}

void Logger::log(ELogLevel level, std::string_view message, const Failure& failure) {
  if (!is_enabled(level)) {
    return;
  }
  std::string text(message);
  text += ":\n";
  text += format_failure(failure);
  log(level, text);
}

} // mole
