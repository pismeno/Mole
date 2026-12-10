#pragma once

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
struct SceneContext;

/**
 * @brief Draws the node menu items into an already open popup or menu. target = NodeID::INVALID means the scene
 * root (only "Add Node"); a node gets "Add Child" and the node actions ("Delete"), run through the ActionRegistry.
 */
Result<void> render_node_menu(const ActionRegistry& action_registry, const SceneContext& scene_context, NodeID target);

} // mole
