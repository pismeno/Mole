#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view EDIT_UNDO = "edit.undo";
inline constexpr std::string_view EDIT_REDO = "edit.redo";

/** @brief Undo/redo actions on the open scene's command history. */
[[nodiscard]] std::span<const Action> get_edit_actions();

} // mole
