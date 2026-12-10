#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>
#include <vector>

#include "editor/scene_context.hpp"
#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

class ActionRegistry;
class NodeOperations;
class Scene;
class SceneSelection;
struct EditorContext;

/**
 * @brief Shows the scene node tree. Lets the user select nodes, reparent them by drag and drop, and add or delete them
 * through the context menu.
 */
class SceneHierarchyPanel : public IEditorPanel {
public:
  SceneHierarchyPanel(const EditorContext& context, const SceneContext& scene_context);

  Result<void> render(uint32_t dockspace_id) override;

private:
  /** @brief ImGui drag and drop payload type carrying a NodeID. */
  static constexpr const char* NODE_PAYLOAD_TYPE = "MOLE_NODE";

  Result<void> render_hierarchy_node(NodeID node_id);
  Result<void> render_root_area();
  Result<void> accept_node_drop(NodeID new_parent_id);

  /** @brief Selection revision whose ancestors were last expanded. */
  uint32_t revealed_selection_revision = 0;
  /** @brief Ancestors of a newly selected node, forced open for one frame so the node is visible. */
  std::vector<NodeID> reveal_ancestors;

  SceneContext scene_context; // copy of the session's view (plain pointers, fixed after SceneSession::init)
  Scene* scene;
  SceneSelection* selection;
  NodeOperations* node_operations;

  ActionRegistry* action_registry;
};

} // mole
