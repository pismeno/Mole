#pragma once

#include <chrono>
#include <string_view>

#include "osal/ilog_sink.hpp"

namespace mole {

/** @brief Writes records to stdout (Trace/Info) or stderr (Warn/Error), ANSI-coloured when the console supports it. */
class ConsoleSink : public ILogSink {
public:
  /** @brief Enables colour per stream only if @p allow_color is set and the stream is an interactive console. */
  explicit ConsoleSink(bool allow_color);

  /** @brief Writes one line formatted as "HH:MM:SS.mmm [LEVEL] message". */
  void write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) override;

  /** @brief Flushes stdout and stderr. */
  void flush() override;

private:
  bool color_stdout = false;
  bool color_stderr = false;
};

} // mole
