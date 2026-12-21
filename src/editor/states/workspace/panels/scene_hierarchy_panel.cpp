#include "editor/states/workspace/panels/scene_hierarchy_panel.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/context_menus.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

SceneHierarchyPanel::SceneHierarchyPanel(const EditorContext& context, const SceneContext& scene_context, ProjectAssets* project_assets) :
  scene_context(scene_context),
  scene(scene_context.scene),
  selection(scene_context.selection),
  node_operations(scene_context.node_operations),
  project_assets(project_assets),
  editor_context(&context),
  action_registry(context.action_registry) {}


ActionContext SceneHierarchyPanel::make_action_context(NodeID node) const {
  return ActionContext{
    .editor_context = *editor_context,
    .project_assets = project_assets,
    .scene_context = &scene_context,
    .node = node
  };
}

Result<void> SceneHierarchyPanel::render(uint32_t dockspace_id) {
  if (!scene->is_node_valid(selection->get_selected())) selection->clear();

  // A new selection (e.g. a node just added under a collapsed parent) expands its ancestors once, so it is visible
  if (selection->get_revision() != revealed_selection_revision) {
    revealed_selection_revision = selection->get_revision();
    for (NodeID ancestor = scene->get_nodes_parent(selection->get_selected()); ancestor.is_valid(); ancestor = scene->get_nodes_parent(ancestor)) {
      reveal_ancestors.push_back(ancestor);
    }
  }

  FirstFailure failures;
  ImGuiPanelScope window{WINDOW_NAME};
  if (window) {
    for (NodeID root : scene->get_root_nodes()) {
      failures.keep(render_hierarchy_node(root));
    }
    failures.keep(render_root_area());
  }

  reveal_ancestors.clear();

  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> SceneHierarchyPanel::render_hierarchy_node(NodeID node_id) {
  std::vector<NodeID> children = scene->get_nodes_children(node_id);
  const std::string node_type = std::string(scene->get_node_type(node_id));
  const auto r_uuid = scene->get_uuid(node_id);
  const std::string uuid_short = r_uuid ? r_uuid.value().string_identifier() : "?";
  const std::string uuid_full  = r_uuid ? r_uuid.value().to_string()         : "?";
  
  std::string display_name;
  if (auto r_name_manager = scene->get_manager<NameManager>()) {
    NameManager& name_manager = r_name_manager.value();
    if (auto r_name = name_manager.get_name(node_id)) {
      display_name = std::string(std::move(r_name).value()) + " (" + node_type + " " + uuid_short + ")";
    }
  }
  
  if (display_name.empty()) {
    display_name = node_type + " (" + uuid_short + ")";
  }
  
  const std::string label = display_name + "##" + uuid_full;

  ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
  if (children.empty()) flags |= ImGuiTreeNodeFlags_Leaf;
  if (node_id == selection->get_selected()) flags |= ImGuiTreeNodeFlags_Selected;

  if (std::ranges::find(reveal_ancestors, node_id) != reveal_ancestors.end()) ImGui::SetNextItemOpen(true);

  // Not an if-scope: drag and drop and the context menu must also run for collapsed nodes, and TreePop must follow the
  // children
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
    failures.keep(render_node_menu(*action_registry, make_action_context(node_id)));
  }

  if (tree_node) {
    // The copied child list would still name the destroyed children, so skip them
    if (scene->is_node_valid(node_id)) {
      for (NodeID child : children) {
        failures.keep(render_hierarchy_node(child));
      }
    }
  }

  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> SceneHierarchyPanel::render_root_area() {
  // The empty space below the tree; dropping a node there moves it to the scene root, right-clicking adds a root node
  const ImVec2 available = ImGui::GetContentRegionAvail();
  const ImVec2 size((std::max)(available.x, 1.0f), (std::max)(available.y, ImGui::GetFrameHeight()));
  ImGui::InvisibleButton("##hierarchy_root_area", size);
  MOLE_TRY(accept_node_drop(NodeID::INVALID));

  if (ImGuiPopupContextItemScope popup{}) {
    MOLE_TRY(render_node_menu(*action_registry, make_action_context(NodeID::INVALID)));
  }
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

    if (node_operations->can_reparent(dragged, new_parent_id) && ImGui::AcceptDragDropPayload(NODE_PAYLOAD_TYPE)) {
      MOLE_TRY(node_operations->reparent(dragged, new_parent_id));

      // Expand the target so the moved node stays visible; the target tree node is still the last item, and its open
      // state lives in the window storage under its item ID
      if (new_parent_id.is_valid()) ImGui::GetStateStorage()->SetInt(ImGui::GetItemID(), 1);
    }
  }

  return mole::ok();
}

} // mole
