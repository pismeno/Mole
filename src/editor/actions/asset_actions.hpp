#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view ASSET_OPEN = "asset.open";

/** @brief Actions on ActionContext::asset_path, a source file or folder relative to project://assets/. */
[[nodiscard]] std::span<const Action> get_asset_actions();

} // mole
