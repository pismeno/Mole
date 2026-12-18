#pragma once

/**
 * @brief RAII scopes for ImGui begin/end pairs. Each class calls the matching end function in its destructor, following
 * that pair's rule (always, or only if the begin call returned true).
 *
 * Usage idiom: `if (ImGuiMenuScope menu{"Add Child"}) { ... }`. The end call runs when the `if` statement ends, so
 * `MOLE_TRY` inside the body is safe and never unbalances the ImGui stack.
 *
 * Flags parameters are plain `int` (all ImGui flag types are `typedef int`) so this header does not include imgui.h.
 */

namespace mole {

/** @brief ImGui::Begin / ImGui::End. End() is always called; operator bool is Begin's return (window not collapsed). */
class [[nodiscard]] ImGuiPanelScope {
public:
  /** @param window_flags ImGuiWindowFlags */
  explicit ImGuiPanelScope(const char* name, bool* p_open = nullptr, int window_flags = 0);
  ~ImGuiPanelScope();

  ImGuiPanelScope(const ImGuiPanelScope&) = delete;
  ImGuiPanelScope& operator=(const ImGuiPanelScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/**
 * @brief ImGui::TreeNodeEx / ImGui::TreePop. TreePop() is called only if the node is open and
 * ImGuiTreeNodeFlags_NoTreePushOnOpen is not set.
 */
class [[nodiscard]] ImGuiTreeNodeScope {
public:
  /** @param tree_node_flags ImGuiTreeNodeFlags */
  explicit ImGuiTreeNodeScope(const char* label, int tree_node_flags = 0);
  ~ImGuiTreeNodeScope();

  ImGuiTreeNodeScope(const ImGuiTreeNodeScope&) = delete;
  ImGuiTreeNodeScope& operator=(const ImGuiTreeNodeScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
  bool push_tree;
};

/** @brief ImGui::BeginPopupContextItem / ImGui::EndPopup. EndPopup() is called only if the popup is open. */
class [[nodiscard]] ImGuiPopupContextItemScope {
public:
  /** @param popup_flags ImGuiPopupFlags */
  explicit ImGuiPopupContextItemScope(const char* str_id = nullptr, int popup_flags = 0);
  ~ImGuiPopupContextItemScope();

  ImGuiPopupContextItemScope(const ImGuiPopupContextItemScope&) = delete;
  ImGuiPopupContextItemScope& operator=(const ImGuiPopupContextItemScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginPopupModal / ImGui::EndPopup. EndPopup() is called only if the popup is open. */
class [[nodiscard]] ImGuiPopupModalScope {
public:
  /** @param window_flags ImGuiWindowFlags */
  explicit ImGuiPopupModalScope(const char* name, bool* p_open = nullptr, int window_flags = 0);
  ~ImGuiPopupModalScope();

  ImGuiPopupModalScope(const ImGuiPopupModalScope&) = delete;
  ImGuiPopupModalScope& operator=(const ImGuiPopupModalScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginDisabled / ImGui::EndDisabled. EndDisabled() is always called. */
class [[nodiscard]] ImGuiDisabledScope {
public:
  explicit ImGuiDisabledScope(bool disabled = true);
  ~ImGuiDisabledScope();

  ImGuiDisabledScope(const ImGuiDisabledScope&) = delete;
  ImGuiDisabledScope& operator=(const ImGuiDisabledScope&) = delete;
};

/** @brief ImGui::BeginMenu / ImGui::EndMenu. EndMenu() is called only if the menu is open. */
class [[nodiscard]] ImGuiMenuScope {
public:
  explicit ImGuiMenuScope(const char* label, bool enabled = true);
  ~ImGuiMenuScope();

  ImGuiMenuScope(const ImGuiMenuScope&) = delete;
  ImGuiMenuScope& operator=(const ImGuiMenuScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginCombo / ImGui::EndCombo. EndCombo() is called only if the combo is open. */
class [[nodiscard]] ImGuiComboScope {
public:
  /** @param combo_flags ImGuiComboFlags */
  explicit ImGuiComboScope(const char* label, const char* preview_value, int combo_flags = 0);
  ~ImGuiComboScope();

  ImGuiComboScope(const ImGuiComboScope&) = delete;
  ImGuiComboScope& operator=(const ImGuiComboScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginTabBar / ImGui::EndTabBar. EndTabBar() is called only if the tab bar began. */
class [[nodiscard]] ImGuiTabBarScope {
public:
  /** @param tab_bar_flags ImGuiTabBarFlags */
  explicit ImGuiTabBarScope(const char* str_id, int tab_bar_flags = 0);
  ~ImGuiTabBarScope();

  ImGuiTabBarScope(const ImGuiTabBarScope&) = delete;
  ImGuiTabBarScope& operator=(const ImGuiTabBarScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginTabItem / ImGui::EndTabItem. EndTabItem() is called only if the tab item is selected and shown. */
class [[nodiscard]] ImGuiTabItemScope {
public:
  /** @param tab_item_flags ImGuiTabItemFlags */
  explicit ImGuiTabItemScope(const char* label, bool* p_open = nullptr, int tab_item_flags = 0);
  ~ImGuiTabItemScope();

  ImGuiTabItemScope(const ImGuiTabItemScope&) = delete;
  ImGuiTabItemScope& operator=(const ImGuiTabItemScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginDragDropSource / ImGui::EndDragDropSource.
 The end call happens only if the source is active. */
class [[nodiscard]] ImGuiDragDropSourceScope {
public:
  /** @param drag_drop_flags ImGuiDragDropFlags */
  explicit ImGuiDragDropSourceScope(int drag_drop_flags = 0);
  ~ImGuiDragDropSourceScope();

  ImGuiDragDropSourceScope(const ImGuiDragDropSourceScope&) = delete;
  ImGuiDragDropSourceScope& operator=(const ImGuiDragDropSourceScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::BeginDragDropTarget / ImGui::EndDragDropTarget. The end call happens only if the target is active. */
class [[nodiscard]] ImGuiDragDropTargetScope {
public:
  explicit ImGuiDragDropTargetScope();
  ~ImGuiDragDropTargetScope();

  ImGuiDragDropTargetScope(const ImGuiDragDropTargetScope&) = delete;
  ImGuiDragDropTargetScope& operator=(const ImGuiDragDropTargetScope&) = delete;

  explicit operator bool() const;

private:
  bool open;
};

/** @brief ImGui::PushID / ImGui::PopID. PopID() is always called. */
class [[nodiscard]] ImGuiIdScope {
public:
  explicit ImGuiIdScope(const char* id);
  ~ImGuiIdScope();

  ImGuiIdScope(const ImGuiIdScope&) = delete;
  ImGuiIdScope& operator=(const ImGuiIdScope&) = delete;
};

/** @brief ImGui::PushStyleColor / ImGui::PopStyleColor. PopStyleColor() is always called. */
class [[nodiscard]] ImGuiStyleColorScope {
public:
  /**
   * @param color_index ImGuiCol
   * @param color ImU32
   */
  explicit ImGuiStyleColorScope(int color_index, unsigned int color);
  ~ImGuiStyleColorScope();

  ImGuiStyleColorScope(const ImGuiStyleColorScope&) = delete;
  ImGuiStyleColorScope& operator=(const ImGuiStyleColorScope&) = delete;
};

/**
 * @brief ImGui::PushStyleVar / ImGui::PopStyleVar for a two-component variable. PopStyleVar() is always called. Window
 * variables (e.g. WindowPadding) are read by the next Begin, so declare the scope before the window's own scope.
 */
class [[nodiscard]] ImGuiStyleVarScope {
public:
  /** @param var_index ImGuiStyleVar of an ImVec2 variable */
  explicit ImGuiStyleVarScope(int var_index, float x, float y);
  ~ImGuiStyleVarScope();

  ImGuiStyleVarScope(const ImGuiStyleVarScope&) = delete;
  ImGuiStyleVarScope& operator=(const ImGuiStyleVarScope&) = delete;
};

} // mole
