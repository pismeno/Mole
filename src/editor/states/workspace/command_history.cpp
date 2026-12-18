#include "editor/states/workspace/command_history.hpp"

#include <cstdint>
#include <memory>
#include <utility>

#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/icommand.hpp"
#include "utils/result.hpp"

namespace mole {

CommandHistory::CommandHistory(CommandTimeline* timeline) :
  timeline(timeline) {
  timeline->add_history(this);
}

CommandHistory::~CommandHistory() {
  timeline->remove_history(this);
}

Result<void> CommandHistory::push(std::unique_ptr<ICommand> command) {
  MOLE_TRY(command->execute());
  const uint64_t stamp = timeline->record_edit(this);
  undo_stack.push(Entry{
    .command = std::move(command),
    .stamp = stamp
  });
  redo_stack = {};

  return mole::ok();
}

Result<void> CommandHistory::undo() {
  if (undo_stack.empty()) return mole::ok();

  MOLE_TRY(undo_stack.top().command->undo());
  redo_stack.push(std::move(undo_stack.top()));
  undo_stack.pop();

  return mole::ok();
}

Result<void> CommandHistory::redo() {
  if (redo_stack.empty()) return mole::ok();

  MOLE_TRY(redo_stack.top().command->execute());
  undo_stack.push(std::move(redo_stack.top()));
  redo_stack.pop();

  return mole::ok();
}

bool CommandHistory::can_undo() const {
  return !undo_stack.empty();
}

bool CommandHistory::can_redo() const {
  return !redo_stack.empty();
}

uint64_t CommandHistory::get_undo_stamp() const {
  return undo_stack.empty() ? 0 : undo_stack.top().stamp;
}

uint64_t CommandHistory::get_redo_stamp() const {
  return redo_stack.empty() ? 0 : redo_stack.top().stamp;
}

void CommandHistory::clear_redo() {
  redo_stack = {};
}

} // mole
