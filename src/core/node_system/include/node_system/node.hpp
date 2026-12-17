#pragma once

#include <vector>

#include "node_system/node_types.hpp"

namespace mole {

class Scene;

class Node {
  friend class Scene;

public:
  Node() = default;

  [[nodiscard]] NodeID get_id() const noexcept;
  [[nodiscard]] NodeID get_parent_id() const noexcept;
  [[nodiscard]] const std::vector<NodeID>& get_children_ids() const noexcept;

private:
  NodeID id = NodeID::INVALID;
  NodeID parent_id = NodeID::INVALID;
  std::vector<NodeID> children_ids;
};

} // mole
