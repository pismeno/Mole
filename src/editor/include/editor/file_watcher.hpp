#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <wtr/watcher.hpp>

#include "utils/result.hpp"

namespace mole {

struct EditorContext;

enum class EFileWatchEventType {
  Created,
  Modified,
  Deleted,
  Renamed
};

enum class EFileWatchPathType : uint8_t {
  FILE,
  DIRECTORY
};

struct FileWatchEvent {
  std::filesystem::path path;
  EFileWatchEventType type;
  EFileWatchPathType path_type;
  /** @brief New path of a rename; empty unless type == Renamed. */
  std::filesystem::path renamed_to;
};

class FileWatcher {
public:
  /** @brief Stops the watcher thread before the state its callback writes to is destroyed. */
  ~FileWatcher();

  std::vector<FileWatchEvent> poll_events();

  static Result<std::unique_ptr<FileWatcher>> create(std::string_view watch_path, const EditorContext& editor_context);

private:
  explicit FileWatcher(std::filesystem::path watch_path);

  void start();
  void push_event(std::filesystem::path path, EFileWatchEventType type, EFileWatchPathType path_type, std::filesystem::path renamed_to);

  struct PendingEvent {
    EFileWatchEventType type;
    EFileWatchPathType path_type;
    std::filesystem::path renamed_to;
    std::chrono::steady_clock::time_point last_event_time;
  };

  std::filesystem::path watch_path;

  std::unique_ptr<wtr::watch> watcher;
  std::mutex mutex;
  std::unordered_map<std::filesystem::path, PendingEvent> pending_events;
  static constexpr std::chrono::milliseconds debounce_delay{100};
};

} // namespace mole
