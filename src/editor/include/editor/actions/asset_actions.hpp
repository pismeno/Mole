#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view ASSET_FILE_OPEN = "asset_file.open";
inline constexpr std::string_view ASSET_FILE_RENAME = "asset_file.rename";
inline constexpr std::string_view ASSET_FILE_DELETE = "asset_file.delete";

inline constexpr std::string_view ASSET_SCENE_OPEN = "asset.scene.open";
inline constexpr std::string_view ASSET_MATERIAL_OPEN = "asset.material.open";

/** @brief Actions on ActionContext::asset_path, a source file or folder relative to project://assets/. */
[[nodiscard]] std::span<const Action> get_asset_actions();

} // mole
