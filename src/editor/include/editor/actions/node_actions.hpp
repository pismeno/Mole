#pragma once

#include <span>
#include <string_view>

#include "editor/actions/action.hpp"

namespace mole {

inline constexpr std::string_view NODE_DELETE = "node.delete";

/** @brief Actions on ActionContext::node; they dispatch to NodeOperations, which owns the commands and selection. */
[[nodiscard]] std::span<const Action> get_node_actions();

} // mole
