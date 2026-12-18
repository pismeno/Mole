#include "editor/editor_log.hpp"

#include <chrono>
#include <cstddef>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "osal/ilog_sink.hpp"

namespace mole {

EditorLog::EditorLog(size_t max_pending) :
  max_pending(max_pending) {}

void EditorLog::push(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) {
  std::lock_guard lock(mutex);

  size_t start = 0;
  while (true) {
    size_t end = message.find('\n', start);
    std::string_view line = end == std::string_view::npos ? message.substr(start) : message.substr(start, end - start);
    pending.push_back(EditorLogLine{
      .level = level,
      .time = time,
      .text = std::string(line),
      .continuation = start != 0
    });

    if (end == std::string_view::npos) break;
    start = end + 1;
  }

  while (pending.size() > max_pending) {
    pending.pop_front();
  }
}

std::vector<EditorLogLine> EditorLog::drain() {
  std::lock_guard lock(mutex);
  std::vector<EditorLogLine> lines(std::make_move_iterator(pending.begin()), std::make_move_iterator(pending.end()));
  pending.clear();
  return lines;
}

} // mole
