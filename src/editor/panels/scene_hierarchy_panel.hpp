#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

class Scene;
class SceneSelection;
struct SceneContext;

/**
 * @brief Shows the scene node tree and lets the user select a node.
 */
class SceneHierarchyPanel : public IEditorPanel {
public:
  explicit SceneHierarchyPanel(const SceneContext& scene_context);

  Result<void> render(uint32_t dockspace_id) override;

private:
  void render_hierarchy_node(NodeID node_id);

  Scene* scene;
  SceneSelection* selection;
};

} // mole
