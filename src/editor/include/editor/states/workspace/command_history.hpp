#pragma once

#include <cstdint>
#include <memory>
#include <stack>

#include "editor/states/workspace/icommand.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandTimeline;

/**
 * @brief Undo/redo stacks of one kind of edit (the open scene's nodes, the project's asset files). Registered with a
 * CommandTimeline for its lifetime, which stamps every pushed command so undo/redo can pick the most recent edit
 * across histories. Neither copyable nor movable, since the timeline holds its address.
 */
class CommandHistory {
public:
  explicit CommandHistory(CommandTimeline* timeline);
  ~CommandHistory();

  CommandHistory(const CommandHistory&) = delete;
  CommandHistory& operator=(const CommandHistory&) = delete;

  /** @brief Executes the command and records it; a failed command is dropped. Clears the redo of every history on the timeline. */
  Result<void> push(std::unique_ptr<ICommand> command);
  /** @brief Undoes this history's last command. Nothing to undo is a no-op. Use CommandTimeline::undo to follow the user's edit order. */
  Result<void> undo();
  /** @brief Redoes this history's last undone command. Nothing to redo is a no-op. */
  Result<void> redo();

  /** @brief Whether there is a command to undo. */
  [[nodiscard]] bool can_undo() const;
  /** @brief Whether there is an undone command to redo. */
  [[nodiscard]] bool can_redo() const;
  /** @brief Timeline stamp of the command undo() would revert; only meaningful while can_undo(). */
  [[nodiscard]] uint64_t get_undo_stamp() const;
  /** @brief Timeline stamp of the command redo() would reapply; only meaningful while can_redo(). */
  [[nodiscard]] uint64_t get_redo_stamp() const;

private:
  friend class CommandTimeline;

  /** @brief A command with the timeline stamp of the edit that pushed it, kept across undo and redo. */
  struct Entry {
    std::unique_ptr<ICommand> command;
    uint64_t stamp;
  };

  /** @brief Drops the undone commands, when an edit in another history makes them unreachable. */
  void clear_redo();

  std::stack<Entry> undo_stack;
  std::stack<Entry> redo_stack;

  CommandTimeline* timeline;
};

} // mole
