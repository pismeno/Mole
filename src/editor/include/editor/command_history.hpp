#pragma once

#include <stack>
#include <memory>

#include "editor/icommand.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandHistory {
public:
  explicit CommandHistory() = default;
  
  Result<void> push(std::unique_ptr<ICommand> command);
  Result<void> undo();
  Result<void> redo();

  /** @brief Whether there is a command to undo. */
  [[nodiscard]] bool can_undo() const;
  /** @brief Whether there is an undone command to redo. */
  [[nodiscard]] bool can_redo() const;
private:
  std::stack<std::unique_ptr<ICommand>> undo_stack;
  std::stack<std::unique_ptr<ICommand>> redo_stack;
};
  
} // mole