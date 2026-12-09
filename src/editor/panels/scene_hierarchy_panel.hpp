#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>

#include "node_system/node_types.hpp"
#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandHistory;
class Scene;
class SceneSelection;
struct SceneContext;

template <CReflector TReflector>
class ManagerReflectorBinder;

/**
 * @brief Shows the scene node tree, lets the user select nodes and reparent them by drag and drop.
 */
class SceneHierarchyPanel : public IEditorPanel {
public:
  explicit SceneHierarchyPanel(const SceneContext& scene_context);

  Result<void> render(uint32_t dockspace_id) override;

private:
  /** @brief ImGui drag and drop payload type carrying a NodeID. */
  static constexpr const char* NODE_PAYLOAD_TYPE = "MOLE_NODE";
  
  Result<void> render_hierarchy_node(NodeID node_id);
  Result<void> render_root_drop_target();
  Result<void> render_node_add_menu(NodeID parent_id);
  Result<void> accept_node_drop(NodeID new_parent_id);
  [[nodiscard]] bool can_reparent(NodeID node_id, NodeID new_parent_id) const;
  Result<void> reparent_node(NodeID node_id, NodeID new_parent_id);
  Result<void> destroy_node(NodeID node_id);

  Scene* scene;
  SceneSelection* selection;
  CommandHistory* command_history;
  const ManagerReflectorBinder<JsonReadReflector>* read_binder;
  const ManagerReflectorBinder<JsonWriteReflector>* write_binder;
};

} // mole
