#include "node_system/node.hpp"

#include <vector>

#include "node_system/node_types.hpp"

namespace mole {

NodeID Node::get_id() const noexcept { return id; }

NodeID Node::get_parent_id() const noexcept { return parent_id; }

const std::vector<NodeID>& Node::get_children_ids() const noexcept { return children_ids; }

} // mole
