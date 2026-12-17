#pragma once

#include "node_system/node_types.hpp"

namespace mole {

/**
 * @brief Modal dialogs tied to one open scene, owned by its SceneSession; requested between frames (from actions),
 * shown from the next frame on, and the dialog commits its edit itself.
 */
class ISceneDialogs {
public:
  virtual ~ISceneDialogs() = default;

  /** @brief Requests the node type picker; the picked type is created under parent_id (NodeID::INVALID = scene root). Replaces an earlier pending request. */
  virtual void request_add_node(NodeID parent_id) = 0;
};

} // mole
