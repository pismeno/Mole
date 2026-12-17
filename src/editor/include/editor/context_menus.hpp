#pragma once

#include <cstdint>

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

/** @brief An asset menu item that needs input from the caller (a dialog) before its action can be queued. */
enum class EAssetMenuRequest : uint8_t {
  NONE,
  /** @brief Ask for the new name, then queue ASSET_RENAME with it. */
  RENAME
};

/**
 * @brief Draws the asset menu items into an already open popup or menu, for action_context.asset_path (a file or folder
 * relative to project://assets/). Items that need no input are queued through the ActionRegistry; for "Rename..." the
 * clicked request is returned instead, so the caller can open its dialog.
 */
Result<EAssetMenuRequest> render_asset_menu(ActionRegistry& action_registry, const ActionContext& action_context);

} // mole
