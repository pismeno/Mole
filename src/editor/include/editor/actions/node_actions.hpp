#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view NODE_ADD = "node.add";
inline constexpr std::string_view NODE_DELETE = "node.delete";
inline constexpr std::string_view NODE_RENAME = "node.rename";

/**
 * @brief Actions on ActionContext::node; they dispatch to NodeOperations, which owns the commands and selection, or,
 * when they need user input, to SceneContext::scene_modals.
 */
[[nodiscard]] std::span<const Action> get_node_actions();

} // mole
