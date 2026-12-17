#pragma once

#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
struct ActionContext;

/**
 * @brief Draws the node menu items into an already open popup or menu, for action_context.node (scene_context must be
 * set). NodeID::INVALID means the scene root (only "Add Node"); a node gets "Add Child" and the node actions
 * ("Delete"), queued through the ActionRegistry.
 */
Result<void> render_node_menu(ActionRegistry& action_registry, const ActionContext& action_context);

/**
 * @brief Draws the asset menu items into an already open popup or menu, for action_context.asset_path (a file or folder
 * relative to project://assets/). Every item is queued through the ActionRegistry; "Rename..." requests the rename
 * dialog through action_context.workspace_dialogs.
 */
Result<void> render_asset_menu(ActionRegistry& action_registry, const ActionContext& action_context);

} // mole
