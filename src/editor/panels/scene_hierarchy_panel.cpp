#include "editor/panels/scene_hierarchy_panel.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include <imgui.h>

#include "editor/scene_context.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

SceneHierarchyPanel::SceneHierarchyPanel(const SceneContext& scene_context) :
  scene(scene_context.scene),
  selection(scene_context.selection) {}

Result<void> SceneHierarchyPanel::render(uint32_t dockspace_id) {
  if (!scene->is_node_valid(selection->get_selected())) selection->clear();

  if (ImGui::Begin("Scene Hierarchy")) {
    for (NodeID root : scene->get_root_nodes()) {
      render_hierarchy_node(root);
    }
  }
  ImGui::End();
  return mole::ok();
}

void SceneHierarchyPanel::render_hierarchy_node(NodeID node_id) {
  std::vector<NodeID> children = scene->get_nodes_children(node_id);
  auto node_type = std::string(scene->get_node_type(node_id));
  auto r_uuid = scene->get_uuid(node_id);
  
  std::string label = r_uuid
      ? node_type + " (" + r_uuid.value().string_identifier() + ")##" + r_uuid.value().to_string()
      : node_type + " (?)##?";

  ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
  if (children.empty()) flags |= ImGuiTreeNodeFlags_Leaf;
  if (node_id == selection->get_selected()) flags |= ImGuiTreeNodeFlags_Selected;

  bool open = ImGui::TreeNodeEx(label.c_str(), flags);
  if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
    selection->select(node_id);
  }

  if (open) {
    for (NodeID child : children) {
      render_hierarchy_node(child);
    }
    ImGui::TreePop();
  }
}

} // mole
