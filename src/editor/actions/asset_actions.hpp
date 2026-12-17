#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view ASSET_OPEN = "asset.open";
inline constexpr std::string_view ASSET_RENAME = "asset.rename";
inline constexpr std::string_view ASSET_DELETE = "asset.delete";

/** @brief Actions on ActionContext::asset_path, a source file or folder relative to project://assets/. */
[[nodiscard]] std::span<const Action> get_asset_actions();

} // mole
