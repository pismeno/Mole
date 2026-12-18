#include "editor/states/workspace/scene_selection.hpp"

#include <cstdint>

#include "node_system/node_types.hpp"

namespace mole {

void SceneSelection::select(NodeID node_id) {
  if (node_id == selected) return;
  selected = node_id;
  ++revision;
}

void SceneSelection::clear() {
  select(NodeID::INVALID);
}

NodeID SceneSelection::get_selected() const {
  return selected;
}

uint32_t SceneSelection::get_revision() const {
  return revision;
}

} // mole
