#pragma once

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

class NodeOperations;
class Scene;

/**
 * @brief Draws the node menu items into an already open popup or menu. target = NodeID::INVALID means the scene
 * root (only "Add Node"); a node gets "Add Child" and "Delete".
 */
Result<void> render_node_menu(NodeOperations& node_operations, const Scene& scene, NodeID target);

} // mole
