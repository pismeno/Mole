#include "editor/states/workspace/panels/node_inspector_panel.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include <imgui.h>
#include <nlohmann/json.hpp>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/edit_node_manager_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/inode_manager.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/first_failure.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

NodeInspectorPanel::NodeInspectorPanel(const EditorContext& context, const SceneContext& scene_context) :
  im_gui_binder(context.node_system_context->manager_reflector_binder_factory->create_binder<ImGuiReflector>()),
  scene(scene_context.scene),
  selection(scene_context.selection),
  read_binder(scene_context.read_binder),
  command_history(scene_context.command_history) {}

NodeInspectorPanel::~NodeInspectorPanel() = default;

Result<void> NodeInspectorPanel::render(uint32_t dockspace_id) {
  if (selection->get_revision() != seen_selection_revision) {
    seen_selection_revision = selection->get_revision();
    clean_snapshots.clear();
  }

  FirstFailure failures;
  NodeID selected = selection->get_selected();
  ImGuiPanelScope window{WINDOW_NAME};
  if (window && scene->is_node_valid(selected)) {
    for (INodeManager* manager : scene->get_node_managers(selected)) {
      if (manager->get_name() == NameManager::TYPE_ID) continue;
      failures.keep(render_manager(manager, selected));
    }
  }
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> NodeInspectorPanel::render_manager(INodeManager* manager, NodeID selected) {
  std::string type_id = manager->get_name();
  const auto* entry = im_gui_binder->get_entry(type_id);
  if (!entry) return mole::ok();

  ImGuiIdScope id_scope(type_id.c_str());
  if (!ImGui::CollapsingHeader(type_id.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) return mole::ok();

  nlohmann::json after;
  ImGuiReflector reflector(after);
  entry->reflect(manager, selected, reflector, *scene);

  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(selected), "manager {}", type_id);

  if (reflector.is_changed()) {
    MOLE_TRY(EditNodeManagerCommand::apply(*scene, *read_binder, node_uuid, type_id, after), "manager {}", type_id); // live preview
  }

  // Checkboxes and similar change and finish in a single frame, without ever reporting an active drag
  bool committed = reflector.is_edit_committed() || (reflector.is_changed() && !reflector.is_editing_active());
  auto snapshot_it = clean_snapshots.find(type_id);
  if (committed && snapshot_it != clean_snapshots.end() && snapshot_it->second != after) {
    MOLE_TRY(command_history->push(std::make_unique<EditNodeManagerCommand>(scene, read_binder, node_uuid, type_id, snapshot_it->second, after)), "manager {}", type_id);
  }

  if (!reflector.is_editing_active()) {
    clean_snapshots[type_id] = std::move(after);
  }

  return mole::ok();
}

} // mole
