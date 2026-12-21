#pragma once

#include "node_system/inode_manager.hpp"

#include <cassert>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "node_system/node_types.hpp"
#include "utils/creflector.hpp"
#include "utils/result.hpp"
#include "utils/string_hash.hpp"

namespace mole {

class INodeResolver;
  
class NameManager : public NodeManager<NameManager> {
public:
  explicit NameManager();

  static constexpr const char* TYPE_ID = "name_manager";

  bool has_name(NodeID node_id) const;
  Result<std::string_view> get_name(NodeID node_id) const;
  Result<void> set_name(NodeID node_id, std::string name);
  std::vector<NodeID> get_nodes(std::string_view name);
  
  void on_node_require_manager(NodeID node_id) noexcept override;
  void on_node_destroyed(NodeID node_id) noexcept override;
  void on_scene_clear() noexcept override;

  template <CReflector TReflector>
  void reflect(NodeID node_id, TReflector& re, INodeResolver& node_resolver) {
    if (!has_name(node_id)) return;

    if constexpr (TReflector::is_writing()) {
      serialize(re, "name", names[node_id.index()]);
    } else {
      std::string name = names[node_id.index()];
      serialize(re, "name", name);
      if (name != names[node_id.index()]) {
        auto r_set_name = set_name(node_id, std::move(name));
        assert(r_set_name && "Shouldn't fail, has_name was checked above");
      }
    }
  }

private:
  /**
   * @brief Removes the node from its current name's entry in name_to_nodes (and the entry itself once it's empty).
   * Leaves names[] untouched.
   */
  void unlink_name(NodeID node_id) noexcept;

  std::unordered_map<std::string, std::vector<NodeID>, StringHash, std::equal_to<>> name_to_nodes;
  std::vector<std::string> names;
  std::vector<NodeID> name_owners; // Indexed by NodeID.index(), the full ID (with generation) of the named node, INVALID if none
};

} // mole
