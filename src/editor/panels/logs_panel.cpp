#include "editor/panels/logs_panel.hpp"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/editor_log.hpp"
#include "osal/ilog_sink.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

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

/** @brief "HH:MM:SS.mmm [LEVEL] text"; continuation lines are indented to align under the first line's text. */
std::string format_line(const EditorLogLine& line) {
  std::string prefix = std::format("{} [{}] ", format_time(line.time), level_label(line.level));
  if (line.continuation) prefix.assign(prefix.size(), ' ');
  return prefix + line.text;
}

} // namespace

LogsPanel::LogsPanel(const EditorContext& context) : 
  editor_log(context.editor_log) {}
  
Result<void> LogsPanel::render(uint32_t dockspace_id) {
  std::vector<EditorLogLine> new_lines = editor_log->drain();
  lines.insert(lines.end(), new_lines.begin(), new_lines.end());

  ImGui::Begin("Logs");
  for (const EditorLogLine& line : lines) {
    std::string text = format_line(line);
    ImGui::TextUnformatted(text.c_str(), text.c_str() + text.size());
  }
  ImGui::End();

  return mole::ok();
}
  
} // mole