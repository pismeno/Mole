#include "editor/actions/edit_actions.hpp"

#include <array>
#include <span>

#include "editor/actions/action.hpp"
#include "editor/command_history.hpp"
#include "editor/scene_context.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

bool can_undo(const ActionContext& context) {
  return context.scene_context && context.scene_context->command_history->can_undo();
}

Result<void> undo(const ActionContext& context) {
  MOLE_TRY(context.scene_context->command_history->undo());
  return mole::ok();
}

bool can_redo(const ActionContext& context) {
  return context.scene_context && context.scene_context->command_history->can_redo();
}

Result<void> redo(const ActionContext& context) {
  MOLE_TRY(context.scene_context->command_history->redo());
  return mole::ok();
}

constexpr std::array EDIT_ACTIONS{
  Action{
    .id = EDIT_UNDO,
    .label = "Undo",
    .enabled = &can_undo,
    .run = &undo
  },
  Action{
    .id = EDIT_REDO,
    .label = "Redo",
    .enabled = &can_redo,
    .run = &redo
  }
};

} // anonymous

std::span<const Action> get_edit_actions() {
  return EDIT_ACTIONS;
}

} // mole
