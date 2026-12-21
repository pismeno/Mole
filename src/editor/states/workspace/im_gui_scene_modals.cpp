#include "editor/states/workspace/im_gui_scene_modals.hpp"

#include <cfloat>
#include <string>
#include <string_view>

#include <imgui.h>

#include "editor/im_gui_modals.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr const char* ADD_NODE_POPUP = "Add Node";
constexpr float ADD_NODE_MIN_WIDTH = 260.0f;
constexpr float ADD_NODE_PADDING_X = 20.0f;
constexpr float ADD_NODE_PADDING_Y = 16.0f;
constexpr const char* NODE_RENAME_POPUP = "Rename Node";
constexpr float NODE_RENAME_INPUT_WIDTH = 300.0f;

} // anonymous

ImGuiSceneModals::ImGuiSceneModals(const SceneContext& scene_context) :
  scene(scene_context.scene),
  node_operations(scene_context.node_operations) {}

void ImGuiSceneModals::request_add_node(NodeID parent_id) {
  requested_add_node = parent_id;
}

void ImGuiSceneModals::request_node_rename(NodeID node_id) {
  requested_node_rename = node_id;
}

Result<void> ImGuiSceneModals::render() {
  // OpenPopup and BeginPopupModal are both called here, so they always share the same ID stack
  if (requested_add_node) {
    add_node_parent = *requested_add_node;
    requested_add_node.reset();
    ImGui::OpenPopup(ADD_NODE_POPUP);
  }

  if (requested_node_rename) {
    rename_node = *requested_node_rename;
    requested_node_rename.reset();
    // Documented normal path: the node was undone or deleted between the request and this frame, so it isn't opened
    if (scene->is_node_valid(rename_node)) {
      MOLE_TRY_ASSIGN(const NameManager& name_manager, scene->get_manager<NameManager>(), "opening the node rename modal");
      MOLE_TRY_ASSIGN(std::string_view current_name, name_manager.get_name(rename_node), "opening the node rename modal");
      // Prefilled with the current name
      rename_old_name = current_name;
      fill_buffer(rename_buffer, current_name);
      ImGui::OpenPopup(NODE_RENAME_POPUP);
    }
  }

  MOLE_TRY(render_add_node_modal());
  MOLE_TRY(render_node_rename_modal());

  return mole::ok();
}

Result<void> ImGuiSceneModals::render_add_node_modal() {
  // These apply to the next Begin, which is the modal's
  center_next_modal();
  ImGui::SetNextWindowSizeConstraints(ImVec2(ADD_NODE_MIN_WIDTH, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
  ImGuiStyleVarScope padding{ImGuiStyleVar_WindowPadding, ADD_NODE_PADDING_X, ADD_NODE_PADDING_Y};
  if (ImGuiPopupModalScope modal{ADD_NODE_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove}) {
    close_modal_on_outside_click();
    // Documented normal path: the parent was undone or deleted while the modal was open, so there is nothing to add to
    if (add_node_parent.is_valid() && !scene->is_node_valid(add_node_parent)) {
      ImGui::CloseCurrentPopup();
      return mole::ok();
    }

    // Fetched every frame: the views point into the scene's node type definitions
    for (std::string_view type : scene->get_node_types()) {
      if (ImGui::Selectable(std::string(type).c_str())) {
        ImGui::CloseCurrentPopup();
        MOLE_TRY(node_operations->create_child(add_node_parent, type), "adding a '{}' node", type);
      }
    }

    ImGui::Separator();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
  }

  return mole::ok();
}

Result<void> ImGuiSceneModals::render_node_rename_modal() {
  center_next_modal();
  if (ImGuiPopupModalScope modal{NODE_RENAME_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove}) {
    close_modal_on_outside_click();
    // Documented normal path: the node was undone or deleted while the modal was open, so there is nothing to rename
    if (!scene->is_node_valid(rename_node)) {
      ImGui::CloseCurrentPopup();
      return mole::ok();
    }

    ImGui::Text("Rename '%s' to:", rename_old_name.c_str());
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(NODE_RENAME_INPUT_WIDTH);
    const bool submitted = ImGui::InputText("##node_name", rename_buffer.data(), rename_buffer.size(), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    const std::string_view new_name = rename_buffer.data();

    bool confirmed = submitted && !new_name.empty();
    {
      ImGuiDisabledScope disabled(new_name.empty());
      if (ImGui::Button("Rename")) confirmed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();

    if (confirmed) {
      ImGui::CloseCurrentPopup();
      MOLE_TRY(node_operations->rename(rename_node, std::string(new_name)));
    }
  }

  return mole::ok();
}

} // mole
