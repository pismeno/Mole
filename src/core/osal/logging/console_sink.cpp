#include "osal/console_sink.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <format>
#include <iostream>
#include <ostream>
#include <string>
#include <string_view>

#ifdef MOLE_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <unistd.h>
#endif

#include "osal/ilog_sink.hpp"

namespace mole {

namespace {

bool enable_color(FILE* stream) {
#ifdef MOLE_PLATFORM_WINDOWS
  HANDLE handle = GetStdHandle(stream == stderr ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
  if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
    return false;
  }

  DWORD mode = 0;
  if (!GetConsoleMode(handle, &mode)) {
    return false; // redirected to a file or pipe
  }

  return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
  return isatty(fileno(stream)) != 0;
#endif
}

std::string format_time(std::chrono::system_clock::time_point time) {
  std::time_t t = std::chrono::system_clock::to_time_t(time);
  std::tm tm{};
#ifdef MOLE_PLATFORM_WINDOWS
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch()).count() % 1000;
  return std::format("{:02}:{:02}:{:02}.{:03}", tm.tm_hour, tm.tm_min, tm.tm_sec, ms);
}

std::string_view level_label(ELogLevel level) {
  switch (level) {
    case ELogLevel::Trace: return "TRACE";
    case ELogLevel::Info: return "INFO";
    case ELogLevel::Warn: return "WARN";
    case ELogLevel::Error: return "ERROR";
  }
  return "?";
}

std::string_view level_color(ELogLevel level) {
  switch (level) {
    case ELogLevel::Trace: return "\x1b[90m";
    case ELogLevel::Info: return "";
    case ELogLevel::Warn: return "\x1b[33m";
    case ELogLevel::Error: return "\x1b[31m";
  }
  return "";
}

constexpr std::string_view COLOR_RESET = "\x1b[0m";

} // namespace

ConsoleSink::ConsoleSink(bool allow_color) {
  color_stdout = allow_color && enable_color(stdout);
  color_stderr = allow_color && enable_color(stderr);
}

void ConsoleSink::write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) {
  bool to_stderr = level == ELogLevel::Warn || level == ELogLevel::Error;
  std::ostream& stream = to_stderr ? std::cerr : std::cout;
  bool use_color = to_stderr ? color_stderr : color_stdout;

  std::string_view color = use_color ? level_color(level) : std::string_view{};
  std::string_view reset = color.empty() ? std::string_view{} : COLOR_RESET;

  stream << std::format("{}{} [{}] {}{}\n", color, format_time(time), level_label(level), message, reset);
}

void ConsoleSink::flush() {
  std::cout.flush();
  std::cerr.flush();
}

} // mole
