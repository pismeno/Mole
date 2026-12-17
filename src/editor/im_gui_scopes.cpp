#include "editor/im_gui_scopes.hpp"

#include <imgui.h>

namespace mole {

ImGuiPanelScope::ImGuiPanelScope(const char* name, bool* p_open, int window_flags) :
  open(ImGui::Begin(name, p_open, window_flags)) {}

ImGuiPanelScope::~ImGuiPanelScope() {
  ImGui::End(); // Begin is always matched, even when it returned false
}

ImGuiPanelScope::operator bool() const {
  return open;
}

ImGuiTreeNodeScope::ImGuiTreeNodeScope(const char* label, int tree_node_flags) :
  open(ImGui::TreeNodeEx(label, tree_node_flags)),
  push_tree((tree_node_flags & ImGuiTreeNodeFlags_NoTreePushOnOpen) == 0) {}

ImGuiTreeNodeScope::~ImGuiTreeNodeScope() {
  if (open && push_tree) ImGui::TreePop();
}

ImGuiTreeNodeScope::operator bool() const {
  return open;
}

ImGuiPopupContextItemScope::ImGuiPopupContextItemScope(const char* str_id, int popup_flags) :
  open(ImGui::BeginPopupContextItem(str_id, popup_flags)) {}

ImGuiPopupContextItemScope::~ImGuiPopupContextItemScope() {
  if (open) ImGui::EndPopup();
}

ImGuiPopupContextItemScope::operator bool() const {
  return open;
}

ImGuiPopupModalScope::ImGuiPopupModalScope(const char* name, bool* p_open, int window_flags) :
  open(ImGui::BeginPopupModal(name, p_open, window_flags)) {}

ImGuiPopupModalScope::~ImGuiPopupModalScope() {
  if (open) ImGui::EndPopup();
}

ImGuiPopupModalScope::operator bool() const {
  return open;
}

ImGuiDisabledScope::ImGuiDisabledScope(bool disabled) {
  ImGui::BeginDisabled(disabled);
}

ImGuiDisabledScope::~ImGuiDisabledScope() {
  ImGui::EndDisabled(); // BeginDisabled is always matched, also when disabled is false
}

ImGuiMenuScope::ImGuiMenuScope(const char* label, bool enabled) :
  open(ImGui::BeginMenu(label, enabled)) {}

ImGuiMenuScope::~ImGuiMenuScope() {
  if (open) ImGui::EndMenu();
}

ImGuiMenuScope::operator bool() const {
  return open;
}

ImGuiComboScope::ImGuiComboScope(const char* label, const char* preview_value, int combo_flags) :
  open(ImGui::BeginCombo(label, preview_value, combo_flags)) {}

ImGuiComboScope::~ImGuiComboScope() {
  if (open) ImGui::EndCombo();
}

ImGuiComboScope::operator bool() const {
  return open;
}

ImGuiTabBarScope::ImGuiTabBarScope(const char* str_id, int tab_bar_flags) :
  open(ImGui::BeginTabBar(str_id, tab_bar_flags)) {}

ImGuiTabBarScope::~ImGuiTabBarScope() {
  if (open) ImGui::EndTabBar();
}

ImGuiTabBarScope::operator bool() const {
  return open;
}

ImGuiTabItemScope::ImGuiTabItemScope(const char* label, bool* p_open, int tab_item_flags) :
  open(ImGui::BeginTabItem(label, p_open, tab_item_flags)) {}

ImGuiTabItemScope::~ImGuiTabItemScope() {
  if (open) ImGui::EndTabItem();
}

ImGuiTabItemScope::operator bool() const {
  return open;
}

ImGuiDragDropSourceScope::ImGuiDragDropSourceScope(int drag_drop_flags) :

  open(ImGui::BeginDragDropSource(drag_drop_flags)) {}

ImGuiDragDropSourceScope::~ImGuiDragDropSourceScope() {
  if (open) ImGui::EndDragDropSource();
}

ImGuiDragDropSourceScope::operator bool() const {
  return open;
}

ImGuiDragDropTargetScope::ImGuiDragDropTargetScope() :
  open(ImGui::BeginDragDropTarget()) {}

ImGuiDragDropTargetScope::~ImGuiDragDropTargetScope() {
  if (open) ImGui::EndDragDropTarget();
}

ImGuiDragDropTargetScope::operator bool() const {
  return open;
}

ImGuiIdScope::ImGuiIdScope(const char* id) {
  ImGui::PushID(id);
}

ImGuiIdScope::~ImGuiIdScope() {
  ImGui::PopID();
}

ImGuiStyleColorScope::ImGuiStyleColorScope(int color_index, unsigned int color) {
  ImGui::PushStyleColor(color_index, color);
}

ImGuiStyleColorScope::~ImGuiStyleColorScope() {
  ImGui::PopStyleColor();
}

ImGuiStyleVarScope::ImGuiStyleVarScope(int var_index, float x, float y) {
  ImGui::PushStyleVar(var_index, ImVec2(x, y));
}

ImGuiStyleVarScope::~ImGuiStyleVarScope() {
  ImGui::PopStyleVar();
}

} // mole
