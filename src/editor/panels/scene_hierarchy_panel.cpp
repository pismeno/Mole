#include "editor/panels/scene_hierarchy_panel.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "editor/command_history.hpp"
#include "editor/commands/destroy_node_command.hpp"
#include "editor/commands/reparent_node_command.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/scene_context.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

SceneHierarchyPanel::SceneHierarchyPanel(const SceneContext& scene_context) :
  scene(scene_context.scene),
  selection(scene_context.selection),
  command_history(scene_context.command_history),
  read_binder(scene_context.read_binder),
  write_binder(scene_context.write_binder) {}

Result<void> SceneHierarchyPanel::render(uint32_t dockspace_id) {
  if (!scene->is_node_valid(selection->get_selected())) selection->clear();

  FirstFailure failures;
  ImGuiWindowScope window{"Scene Hierarchy"};
  if (window) {
    for (NodeID root : scene->get_root_nodes()) {
      failures.keep(render_hierarchy_node(root));
    }
    failures.keep(render_root_drop_target());
  }

  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> SceneHierarchyPanel::render_node_add_menu(NodeID parent_id) {
  if (ImGuiMenuScope menu{"Add Child"}) {
    for (std::string_view type : scene->get_node_types()) {
      if (ImGui::MenuItem(std::string(type).c_str())) {
        (void)scene->create_node(parent_id, type);
      }
    }
  }
  return mole::ok();
}

Result<void> SceneHierarchyPanel::render_hierarchy_node(NodeID node_id) {
  std::vector<NodeID> children = scene->get_nodes_children(node_id);
  auto node_type = std::string(scene->get_node_type(node_id));
  auto r_uuid = scene->get_uuid(node_id);

  std::string display_name = r_uuid ? node_type + " (" + r_uuid.value().string_identifier() + ")" : node_type + " (?)";
  std::string label = display_name + "##" + (r_uuid ? r_uuid.value().to_string() : std::string("?"));

  ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
  if (children.empty()) flags |= ImGuiTreeNodeFlags_Leaf;
  if (node_id == selection->get_selected()) flags |= ImGuiTreeNodeFlags_Selected;

  ImGuiTreeNodeScope tree_node(label.c_str(), flags);
  if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
    selection->select(node_id);
  }

  // Drag and drop must follow the tree node directly, they act on the last submitted item
  if (ImGuiDragDropSourceScope source{}) {
    ImGui::SetDragDropPayload(NODE_PAYLOAD_TYPE, &node_id, sizeof(NodeID));
    ImGui::TextUnformatted(display_name.c_str());
  }
  FirstFailure failures;
  failures.keep(accept_node_drop(node_id));

  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) selection->select(node_id);

  if (ImGuiPopupContextItemScope popup{}) {
    failures.keep(render_node_add_menu(node_id));
    ImGui::Separator();
    if (ImGui::MenuItem("Delete")) failures.keep(destroy_node(node_id));
  }

  if (tree_node) {
    if (scene->is_node_valid(node_id)) {
      for (NodeID child : children) {
        failures.keep(render_hierarchy_node(child));
      }
    }
  }

  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> SceneHierarchyPanel::destroy_node(NodeID node_id) {
  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(node_id));
  MOLE_TRY(command_history->push(std::make_unique<DestroyNodeCommand>(scene, read_binder, write_binder, node_uuid)), "node {}", node_uuid.to_string());

  // The selection may have been the node or one of its descendants; later panels this frame must not see it
  if (!scene->is_node_valid(selection->get_selected())) selection->clear();
  return mole::ok();
}

Result<void> SceneHierarchyPanel::render_root_drop_target() {
  // The empty space below the tree; dropping a node there moves it to the scene root
  const ImVec2 available = ImGui::GetContentRegionAvail();
  const ImVec2 size((std::max)(available.x, 1.0f), (std::max)(available.y, ImGui::GetFrameHeight()));
  ImGui::InvisibleButton("##hierarchy_root_drop_target", size);
  MOLE_TRY(accept_node_drop(NodeID::INVALID));
  return mole::ok();
}

Result<void> SceneHierarchyPanel::accept_node_drop(NodeID new_parent_id) {
  ImGuiDragDropTargetScope target;
  if (!target) return mole::ok();

  // Peek first so invalid targets (self, descendants, current parent) are never highlighted
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  if (payload && payload->IsDataType(NODE_PAYLOAD_TYPE) && payload->DataSize == sizeof(NodeID)) {
    NodeID dragged = NodeID::INVALID;
    std::memcpy(&dragged, payload->Data, sizeof(NodeID));

    if (can_reparent(dragged, new_parent_id) && ImGui::AcceptDragDropPayload(NODE_PAYLOAD_TYPE)) {
      MOLE_TRY(reparent_node(dragged, new_parent_id));

      // Expand the target so the moved node stays visible; the target tree node is still the last item, and its open
      // state lives in the window storage under its item ID
      if (new_parent_id.is_valid()) ImGui::GetStateStorage()->SetInt(ImGui::GetItemID(), 1);
    }
  }

  return mole::ok();
}

bool SceneHierarchyPanel::can_reparent(NodeID node_id, NodeID new_parent_id) const {
  if (!scene->is_node_valid(node_id) || node_id == new_parent_id) return false;
  if (scene->get_nodes_parent(node_id) == new_parent_id) return false;
  if (new_parent_id == NodeID::INVALID) return true;
  return scene->is_node_valid(new_parent_id) && !scene->is_ancestor_of(node_id, new_parent_id);
}

Result<void> SceneHierarchyPanel::reparent_node(NodeID node_id, NodeID new_parent_id) {
  MOLE_TRY_ASSIGN(UUID node_uuid, scene->get_uuid(node_id));
  const NodeID old_parent_id = scene->get_nodes_parent(node_id);

  UUID old_parent_uuid{}; // nil = scene root
  if (old_parent_id.is_valid()) {
    MOLE_TRY_ASSIGN(old_parent_uuid, scene->get_uuid(old_parent_id), "old parent of node {}", node_uuid.to_string());
  }
  UUID new_parent_uuid{};
  if (new_parent_id.is_valid()) {
    MOLE_TRY_ASSIGN(new_parent_uuid, scene->get_uuid(new_parent_id), "new parent of node {}", node_uuid.to_string());
  }

  MOLE_TRY(command_history->push(std::make_unique<ReparentNodeCommand>(scene, node_uuid, old_parent_uuid, new_parent_uuid)), "node {}", node_uuid.to_string());
  return mole::ok();
}

} // mole
