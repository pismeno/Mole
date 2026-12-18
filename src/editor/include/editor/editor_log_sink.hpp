#pragma once

#include <chrono>
#include <string_view>

#include "osal/ilog_sink.hpp"

namespace mole {

class EditorLog;
struct EditorContext;

/** @brief Logger sink that forwards every record to the EditorLog. Owned by the Logger. */
class EditorLogSink : public ILogSink {
public:
  explicit EditorLogSink(const EditorContext& context);

  void write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) override;

private:
  EditorLog* editor_log;
};

} // mole
