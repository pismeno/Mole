#include "editor/states/workspace/panels/logs_panel.hpp"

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
#include "editor/im_gui_scopes.hpp"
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

void append_line(std::string& out, const EditorLogLine& line, std::optional<ELogLevel> filter) {
  if (filter && line.level != *filter) return;
  out += format_line(line);
  out += '\n';
}

const char* level_string(ELogLevel level) {
  switch (level) {
    case ELogLevel::Trace: return "Trace";
    case ELogLevel::Info:  return "Info";
    case ELogLevel::Warn:  return "Warn";
    case ELogLevel::Error: return "Error";
  }
}

constexpr ELogLevel all_log_levels[] = {
    ELogLevel::Trace, ELogLevel::Info, ELogLevel::Warn, ELogLevel::Error
};

} // namespace

LogsPanel::LogsPanel(const EditorContext& context) :
  editor_log(context.editor_log) {}

Result<void> LogsPanel::render_filters(uint32_t dockspace_id) {
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("Level");
  ImGui::SameLine();

  const char* preview = level_filter ? level_string(*level_filter) : "All";
  if (ImGuiComboScope combo{"##level", preview}) {
    bool all_selected = !level_filter.has_value();
    if (ImGui::Selectable("All", all_selected)) {
      level_filter.reset();
      log_text_dirty = true;
    }
    if (all_selected) ImGui::SetItemDefaultFocus();

    for (ELogLevel level : all_log_levels) {
      bool is_selected = level_filter == level;
      if (ImGui::Selectable(level_string(level), is_selected)) {
        level_filter = level;
        log_text_dirty = true;
      }
      if (is_selected) ImGui::SetItemDefaultFocus();
    }
  }

  return mole::ok();
}

Result<void> LogsPanel::render(uint32_t dockspace_id) {
  ImGuiPanelScope panel{"Logs"};

  MOLE_TRY(render_filters(dockspace_id));

  std::vector<EditorLogLine> new_lines = editor_log->drain();
  lines.insert(lines.end(), new_lines.begin(), new_lines.end());

  if (log_text_dirty) {
    log_text.clear();
    for (const EditorLogLine& line : lines) append_line(log_text, line, level_filter);
    log_text_dirty = false;
  } else {
    for (const EditorLogLine& line : new_lines) append_line(log_text, line, level_filter);
  }

  ImGui::InputTextMultiline("##log_text", log_text.data(), log_text.size() + 1, ImVec2(-FLT_MIN, -FLT_MIN), ImGuiInputTextFlags_ReadOnly);

  return mole::ok();

}

} // mole
