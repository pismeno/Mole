#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view SCENE_SAVE = "scene.save";

[[nodiscard]] std::span<const Action> get_scene_actions();

} // mole
