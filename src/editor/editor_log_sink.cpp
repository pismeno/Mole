#include "editor/editor_log_sink.hpp"

#include <chrono>
#include <string_view>

#include "editor/editor_context.hpp"
#include "editor/editor_log.hpp"
#include "osal/ilog_sink.hpp"

namespace mole {

EditorLogSink::EditorLogSink(const EditorContext& context) :
  editor_log(context.editor_log) {}

void EditorLogSink::write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) {
  editor_log->push(level, message, time);
}

} // mole
