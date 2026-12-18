#include "editor/file_watcher.hpp"

#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

#include <wtr/watcher.hpp>

#include "editor/editor_context.hpp"
#include "osal/ifile_system.hpp"
#include "osal/os_context.hpp"
#include "utils/result.hpp"

namespace mole {

FileWatcher::FileWatcher(std::filesystem::path watch_path) :
  watch_path(std::move(watch_path)) {}

FileWatcher::~FileWatcher() {
  // wtr::watch's destructor joins its thread; its callback uses mutex/pending_events, which would otherwise die first
  watcher.reset();
}

Result<std::unique_ptr<FileWatcher>> FileWatcher::create(std::string_view watch_path, const EditorContext& context) {
  MOLE_TRY_ASSIGN(std::filesystem::path resolved, context.os_context->file_system->resolve(watch_path), "{}", watch_path);

  std::unique_ptr<FileWatcher> watcher(new FileWatcher(std::move(resolved)));
  watcher->start();

  return std::move(watcher);
}

void FileWatcher::start() {
  watcher = std::make_unique<wtr::watch>(watch_path, [this](wtr::event const& event) {
    EFileWatchPathType path_type;
    switch (event.path_type) {
      case wtr::event::path_type::file:
      case wtr::event::path_type::hard_link: path_type = EFileWatchPathType::FILE; break;
      case wtr::event::path_type::dir: path_type = EFileWatchPathType::DIRECTORY; break;
      default: return; // includes the library's own `watcher` status events
    }

    switch (event.effect_type) {
      case wtr::event::effect_type::modify: push_event(event.path_name, EFileWatchEventType::Modified, path_type, {}); break;
      case wtr::event::effect_type::create: push_event(event.path_name, EFileWatchEventType::Created, path_type, {}); break;
      case wtr::event::effect_type::destroy: push_event(event.path_name, EFileWatchEventType::Deleted, path_type, {}); break;
      case wtr::event::effect_type::rename: push_event(event.path_name, EFileWatchEventType::Renamed, path_type, event.associated ? event.associated->path_name : std::filesystem::path{}); break;
      default: break; // owner/other effects: not file content changes
    }
  });
}

std::vector<FileWatchEvent> FileWatcher::poll_events() {
  std::lock_guard<std::mutex> lock(mutex);
  std::vector<FileWatchEvent> events_to_process;
  auto now = std::chrono::steady_clock::now();

  for (auto it = pending_events.begin(); it != pending_events.end();) {
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - it->second.last_event_time);
    if (elapsed >= debounce_delay) {
      events_to_process.push_back(FileWatchEvent{
        .path = it->first,
        .type = it->second.type,
        .path_type = it->second.path_type,
        .renamed_to = it->second.renamed_to
      });
      it = pending_events.erase(it);
    } else {
      ++it;
    }
  }

  return events_to_process;
}

void FileWatcher::push_event(std::filesystem::path path, EFileWatchEventType type, EFileWatchPathType path_type, std::filesystem::path renamed_to) {
  std::lock_guard<std::mutex> lock(mutex);

  auto it = pending_events.find(path);
  if (it != pending_events.end()) {
    // Preserve Created status if follow-up modification arrives in the same burst
    if (it->second.type == EFileWatchEventType::Created && type == EFileWatchEventType::Modified) {
      it->second.last_event_time = std::chrono::steady_clock::now();
      return;
    }
    it->second = {type, path_type, std::move(renamed_to), std::chrono::steady_clock::now()};
  } else {
    pending_events[std::move(path)] = {type, path_type, std::move(renamed_to), std::chrono::steady_clock::now()};
  }
}

} // mole
