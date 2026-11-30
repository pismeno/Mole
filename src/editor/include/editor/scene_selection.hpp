#pragma once

#include <cstdint>

#include "node_system/node_types.hpp"

namespace mole {

/**
 * @brief Node selection of a workspace scene, shared between editor panels.
 */
class SceneSelection {
public:
  /** @brief Selects a node, bumping the revision if the selection changed. */
  void select(NodeID node_id);
  /** @brief Clears the selection, bumping the revision if something was selected. */
  void clear();

  [[nodiscard]] NodeID get_selected() const;
  /** @brief Incremented on every selection change, lets panels detect changes without callbacks. */
  [[nodiscard]] uint32_t get_revision() const;

private:
  NodeID selected = NodeID::INVALID;
  uint32_t revision = 0;
};

} // mole
