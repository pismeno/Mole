#pragma once

#include "node_system/node_types.hpp"

namespace mole {

/**
 * @brief Modals tied to one open scene, owned by its SceneSession; requested between frames (from actions),
 * shown from the next frame on, and the modal commits its edit itself.
 */
class ISceneModals {
public:
  virtual ~ISceneModals() = default;

  /** @brief Requests the node type picker; the picked type is created under parent_id (NodeID::INVALID = scene root). Replaces an earlier pending request. */
  virtual void request_add_node(NodeID parent_id) = 0;

  virtual void request_node_rename(NodeID node_id) = 0;
};

} // mole
