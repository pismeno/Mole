#include "editor/states/workspace/command_timeline.hpp"

#include <algorithm>
#include <cstdint>

#include "editor/states/workspace/command_history.hpp"
#include "utils/result.hpp"

namespace mole {

Result<void> CommandTimeline::undo() {
  // The most recent edit has the highest stamp
  CommandHistory* latest = nullptr;
  for (CommandHistory* history : histories) {
    if (history->can_undo() && (!latest || history->get_undo_stamp() > latest->get_undo_stamp())) latest = history;
  }
  // Nothing to undo is the documented no-op, like CommandHistory::undo
  if (!latest) return mole::ok();

  MOLE_TRY(latest->undo());
  return mole::ok();
}

Result<void> CommandTimeline::redo() {
  // Undo went from the highest stamp down, so the most recently undone edit is the lowest stamp of all redo stacks
  CommandHistory* earliest = nullptr;
  for (CommandHistory* history : histories) {
    if (history->can_redo() && (!earliest || history->get_redo_stamp() < earliest->get_redo_stamp())) earliest = history;
  }
  // Nothing to redo is the documented no-op, like CommandHistory::redo
  if (!earliest) return mole::ok();

  MOLE_TRY(earliest->redo());
  return mole::ok();
}

bool CommandTimeline::can_undo() const {
  return std::ranges::any_of(histories, [](const CommandHistory* history) { return history->can_undo(); });
}

bool CommandTimeline::can_redo() const {
  return std::ranges::any_of(histories, [](const CommandHistory* history) { return history->can_redo(); });
}

void CommandTimeline::add_history(CommandHistory* history) {
  histories.push_back(history);
}

void CommandTimeline::remove_history(CommandHistory* history) {
  std::erase(histories, history);
}

uint64_t CommandTimeline::record_edit(const CommandHistory* edited) {
  for (CommandHistory* history : histories) {
    if (history != edited) history->clear_redo();
  }
  return ++last_stamp;
}

} // mole
