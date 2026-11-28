#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "editor/im_gui_reflector.hpp"
#include "node_system/manager_reflector_binder.hpp"
#include "node_system/node_types.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandHistory;
class INodeManager;
class Scene;
class SceneSelection;
struct EditorContext;

/**
 * @brief Shows an editable inspector for the managers of the selected node.
 */
class NodeInspectorPanel : public IEditorPanel {
public:
  explicit NodeInspectorPanel(const EditorContext& context, Scene* scene, SceneSelection* selection, CommandHistory* command_history);
  ~NodeInspectorPanel() override;

  Result<void> render(uint32_t dockspace_id) override;

private:
  Result<void> render_manager(INodeManager* manager, NodeID selected);

  Scene* scene;
  SceneSelection* selection;
  CommandHistory* command_history;

  std::unique_ptr<ManagerReflectorBinder<ImGuiReflector>> im_gui_binder;
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder;

  uint32_t seen_selection_revision = 0;
  /// Manager data of the selected node from the last frame no widget was active, keyed by manager TYPE_ID (undo "before").
  std::unordered_map<std::string, nlohmann::json> clean_snapshots;
};

} // mole
