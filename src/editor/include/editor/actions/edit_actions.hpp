#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view EDIT_UNDO = "edit.undo";
inline constexpr std::string_view EDIT_REDO = "edit.redo";

/** @brief Undo/redo of the most recent edit across all histories (scene and assets), through ActionContext::command_timeline. */
[[nodiscard]] std::span<const Action> get_edit_actions();

} // mole
