#include "editor/panels/node_inspector_panel.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include <imgui.h>
#include <nlohmann/json.hpp>

#include "editor/command_history.hpp"
#include "editor/commands/edit_node_manager_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/inode_manager.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

NodeInspectorPanel::NodeInspectorPanel(const EditorContext& context, Scene* scene, SceneSelection* selection, CommandHistory* command_history) :
  scene(scene),
  selection(selection),
  command_history(command_history),
  im_gui_binder(context.node_system_context->manager_reflector_binder_factory->create_binder<ImGuiReflector>()),
  read_binder(context.node_system_context->manager_reflector_binder_factory->create_binder<JsonReadReflector>()) {}

NodeInspectorPanel::~NodeInspectorPanel() = default;

Result<void> NodeInspectorPanel::render(uint32_t dockspace_id) {
  if (selection->get_revision() != seen_selection_revision) {
    seen_selection_revision = selection->get_revision();
    clean_snapshots.clear();
  }

  Result<void> result = mole::ok();
  NodeID selected = selection->get_selected();
  if (ImGui::Begin("Node Inspector") && scene->is_node_valid(selected)) {
    for (INodeManager* manager : scene->get_node_managers(selected)) {
      auto r_manager = render_manager(manager, selected);
      if (!r_manager && result.is_ok()) result = std::move(r_manager);
    }
  }
  ImGui::End();
  MOLE_TRY(std::move(result));
  return mole::ok();
}

Result<void> NodeInspectorPanel::render_manager(INodeManager* manager, NodeID selected) {
  std::string type_id = manager->get_name();
  const auto* entry = im_gui_binder->get_entry(type_id);
  if (!entry) return mole::ok();

  ImGui::PushID(type_id.c_str());
  bool open = ImGui::CollapsingHeader(type_id.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
  if (!open) {
    ImGui::PopID();
    return mole::ok();
  }

  nlohmann::json after;
  ImGuiReflector reflector(after);
  entry->reflect(manager, selected, reflector, *scene);
  ImGui::PopID();

  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(selected), "manager {}", type_id);

  if (reflector.is_changed()) {
    MOLE_TRY(EditNodeManagerCommand::apply(*scene, *read_binder, node_uuid, type_id, after), "manager {}", type_id); // live preview
  }

  // Checkboxes and similar change and finish in a single frame, without ever reporting an active drag
  bool committed = reflector.is_edit_committed() || (reflector.is_changed() && !reflector.is_editing_active());
  auto snapshot_it = clean_snapshots.find(type_id);
  if (committed && snapshot_it != clean_snapshots.end() && snapshot_it->second != after) {
    MOLE_TRY(command_history->push(std::make_unique<EditNodeManagerCommand>(scene, read_binder.get(), node_uuid, type_id, snapshot_it->second, after)), "manager {}", type_id);
  }

  if (!reflector.is_editing_active()) {
    clean_snapshots[type_id] = std::move(after);
  }

  return mole::ok();
}

} // mole
