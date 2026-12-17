#pragma once

#include <cstdint>
#include <vector>

#include "utils/result.hpp"

namespace mole {

class CommandHistory;

/**
 * @brief Orders the commands of several CommandHistory instances (the open scene's and the project's asset
 * operations), so undo and redo act on the most recent edit, whichever history it is in. Every new edit stamps its
 * command and discards the redo of all histories, like a single history would. Histories register themselves for
 * their lifetime, so the timeline must outlive them.
 */
class CommandTimeline {
public:
  explicit CommandTimeline() = default;

  CommandTimeline(const CommandTimeline&) = delete;
  CommandTimeline& operator=(const CommandTimeline&) = delete;

  /** @brief Undoes the most recent edit of any history. Nothing to undo is a no-op. */
  Result<void> undo();
  /** @brief Redoes the most recently undone edit of any history. Nothing to redo is a no-op. */
  Result<void> redo();

  /** @brief Whether any history has an edit to undo. */
  [[nodiscard]] bool can_undo() const;
  /** @brief Whether any history has an undone edit to redo. */
  [[nodiscard]] bool can_redo() const;

private:
  friend class CommandHistory;

  void add_history(CommandHistory* history);
  void remove_history(CommandHistory* history);
  /** @brief Stamps a new edit pushed to edited, and clears the redo of every other history. Stamps only grow. */
  uint64_t record_edit(const CommandHistory* edited);

  uint64_t last_stamp = 0;
  std::vector<CommandHistory*> histories;
};

} // mole
