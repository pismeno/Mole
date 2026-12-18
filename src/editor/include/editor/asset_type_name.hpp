#pragma once

#include <string>

#include "resources/asset_types.hpp"

namespace mole {

/** @brief Human-readable name of an asset type, for the editor UI. */
[[nodiscard]] std::string asset_type_name(EAssetType type);

} // mole
