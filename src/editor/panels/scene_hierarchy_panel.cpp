#include "editor/panels/scene_hierarchy_panel.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <imgui.h>

#include "editor/command_history.hpp"
#include "editor/commands/destroy_node_command.hpp"
#include "editor/commands/reparent_node_command.hpp"
#include "editor/scene_context.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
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

  Result<void> result = mole::ok();
  if (ImGui::Begin("Scene Hierarchy")) {
    for (NodeID root : scene->get_root_nodes()) {
      auto r_node = render_hierarchy_node(root);
      if (!r_node && result.is_ok()) result = std::move(r_node);
    }
    auto r_root_drop = render_root_drop_target();
    if (!r_root_drop && result.is_ok()) result = std::move(r_root_drop);
  }
  ImGui::End(); // always matched, even on failure

  MOLE_TRY(std::move(result));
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

  bool open = ImGui::TreeNodeEx(label.c_str(), flags);
  if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
    selection->select(node_id);
  }

  // Drag and drop must follow the tree node directly, they act on the last submitted item
  if (ImGui::BeginDragDropSource()) {
    ImGui::SetDragDropPayload(NODE_PAYLOAD_TYPE, &node_id, sizeof(NodeID));
    ImGui::TextUnformatted(display_name.c_str());
    ImGui::EndDragDropSource();
  }
  Result<void> result = accept_node_drop(node_id);

  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) selection->select(node_id);

  if (ImGui::BeginPopupContextItem()) {
    if (ImGui::BeginMenu("Add Child")) {
      ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Delete")) {
      auto r_destroy = destroy_node(node_id);
      if (!r_destroy && result.is_ok()) result = std::move(r_destroy);
    }
    ImGui::EndPopup();
  }

  if (open) {
    // The copied child list would still name the destroyed children, so skip them
    if (scene->is_node_valid(node_id)) {
      for (NodeID child : children) {
        auto r_child = render_hierarchy_node(child);
        if (!r_child && result.is_ok()) result = std::move(r_child);
      }
    }
    ImGui::TreePop();
  }

  MOLE_TRY(std::move(result));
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
  if (!ImGui::BeginDragDropTarget()) return mole::ok();

  Result<void> result = mole::ok();

  // Peek first so invalid targets (self, descendants, current parent) are never highlighted
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  if (payload && payload->IsDataType(NODE_PAYLOAD_TYPE) && payload->DataSize == sizeof(NodeID)) {
    NodeID dragged = NodeID::INVALID;
    std::memcpy(&dragged, payload->Data, sizeof(NodeID));

    if (can_reparent(dragged, new_parent_id) && ImGui::AcceptDragDropPayload(NODE_PAYLOAD_TYPE)) {
      result = reparent_node(dragged, new_parent_id);

      // Expand the target so the moved node stays visible; the target tree node is still the last item, and its open
      // state lives in the window storage under its item ID
      if (result.is_ok() && new_parent_id.is_valid()) ImGui::GetStateStorage()->SetInt(ImGui::GetItemID(), 1);
    }
  }

  ImGui::EndDragDropTarget(); // always matched, even on failure
  MOLE_TRY(std::move(result));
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
