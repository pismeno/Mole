#include "editor/editor.hpp"

#include <imgui.h>

namespace mole {

void Editor::apply_im_gui_styles() {
  ImGui::StyleColorsDark();

  ImGuiStyle& style = ImGui::GetStyle();

  // --- Geometry & Spacing (Modernized) ---
  style.WindowPadding            = ImVec2(10.0f, 10.0f);
  style.FramePadding             = ImVec2(8.0f, 5.0f);
  style.CellPadding              = ImVec2(6.0f, 4.0f);
  style.ItemSpacing              = ImVec2(8.0f, 6.0f);
  style.ItemInnerSpacing         = ImVec2(6.0f, 4.0f);
  style.TouchExtraPadding        = ImVec2(0.0f, 0.0f);
  style.IndentSpacing            = 20.0f;
  style.ScrollbarSize            = 12.0f;
  style.GrabMinSize              = 10.0f;

  // Borders
  style.WindowBorderSize         = 1.0f;
  style.ChildBorderSize          = 1.0f;
  style.PopupBorderSize          = 1.0f;
  style.FrameBorderSize          = 1.0f;
  style.TabBorderSize            = 0.0f;
  style.TabBarBorderSize         = 1.0f;

  // Rounding
  style.WindowRounding           = 6.0f;
  style.ChildRounding            = 4.0f;
  style.FrameRounding            = 4.0f;
  style.PopupRounding            = 6.0f;
  style.ScrollbarRounding        = 6.0f;
  style.GrabRounding             = 4.0f;
  style.TabRounding              = 4.0f;

  // Docking & Alignment
  style.WindowTitleAlign         = ImVec2(0.0f, 0.5f);
  style.WindowMenuButtonPosition = ImGuiDir_Right;
  style.ColorButtonPosition      = ImGuiDir_Right;
  style.ButtonTextAlign          = ImVec2(0.5f, 0.5f);
  style.SelectableTextAlign      = ImVec2(0.0f, 0.5f);
  style.SeparatorTextBorderSize  = 1.0f;
  style.DockingSeparatorSize     = 2.0f;

  // --- Color Palette (Modern Slate + Classic ImGui Blue) ---
  ImVec4* colors = style.Colors;

  // Base surfaces (all alpha = 1.0f for zero unintended bleed-through)
  const ImVec4 bg_darkest    = ImVec4(0.09f, 0.10f, 0.12f, 1.00f); // Docking background / deep inputs
  const ImVec4 bg_window     = ImVec4(0.13f, 0.14f, 0.17f, 1.00f); // Main panel background
  const ImVec4 bg_popup      = ImVec4(0.15f, 0.16f, 0.20f, 1.00f); // Opaque context menus & tooltips
  const ImVec4 bg_widget     = ImVec4(0.19f, 0.21f, 0.25f, 1.00f); // Buttons, frames, inactive tabs
  const ImVec4 bg_widget_hov = ImVec4(0.25f, 0.28f, 0.34f, 1.00f);
  const ImVec4 bg_widget_act = ImVec4(0.30f, 0.34f, 0.41f, 1.00f);

  // Classic ImGui blue modernized for higher contrast
  const ImVec4 accent        = ImVec4(0.24f, 0.52f, 0.88f, 1.00f);
  const ImVec4 accent_hov    = ImVec4(0.31f, 0.59f, 0.95f, 1.00f);
  const ImVec4 accent_act    = ImVec4(0.19f, 0.45f, 0.78f, 1.00f);
  const ImVec4 accent_subtle = ImVec4(0.24f, 0.52f, 0.88f, 0.35f);

  const ImVec4 border        = ImVec4(0.24f, 0.26f, 0.31f, 1.00f);
  const ImVec4 text_main     = ImVec4(0.92f, 0.93f, 0.95f, 1.00f);
  const ImVec4 text_disabled = ImVec4(0.50f, 0.53f, 0.59f, 1.00f);

  // Text
  colors[ImGuiCol_Text]                  = text_main;
  colors[ImGuiCol_TextDisabled]          = text_disabled;
  colors[ImGuiCol_TextSelectedBg]        = accent_subtle;

  // Windows & Popups (Strictly opaque)
  colors[ImGuiCol_WindowBg]              = bg_window;
  colors[ImGuiCol_ChildBg]               = ImVec4(0.11f, 0.12f, 0.15f, 1.00f);
  colors[ImGuiCol_PopupBg]               = bg_popup; // Non-transparent context menus

  // Borders & Separators
  colors[ImGuiCol_Border]                = border;
  colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
  colors[ImGuiCol_Separator]             = border;
  colors[ImGuiCol_SeparatorHovered]      = accent_hov;
  colors[ImGuiCol_SeparatorActive]       = accent_act;

  // Frames (Inputs, Checkboxes, Sliders)
  colors[ImGuiCol_FrameBg]               = bg_darkest;
  colors[ImGuiCol_FrameBgHovered]        = bg_widget;
  colors[ImGuiCol_FrameBgActive]         = bg_widget_hov;

  // Title Bars
  colors[ImGuiCol_TitleBg]               = bg_darkest;
  colors[ImGuiCol_TitleBgActive]         = ImVec4(0.11f, 0.12f, 0.15f, 1.00f);
  colors[ImGuiCol_TitleBgCollapsed]      = bg_darkest;
  colors[ImGuiCol_MenuBarBg]             = ImVec4(0.11f, 0.12f, 0.15f, 1.00f);

  // Scrollbars
  colors[ImGuiCol_ScrollbarBg]           = bg_darkest;
  colors[ImGuiCol_ScrollbarGrab]         = bg_widget;
  colors[ImGuiCol_ScrollbarGrabHovered]  = bg_widget_hov;
  colors[ImGuiCol_ScrollbarGrabActive]   = bg_widget_act;

  // Controls & Buttons
  colors[ImGuiCol_CheckMark]             = accent_hov;
  colors[ImGuiCol_SliderGrab]            = accent;
  colors[ImGuiCol_SliderGrabActive]      = accent_hov;
  colors[ImGuiCol_Button]                = bg_widget;
  colors[ImGuiCol_ButtonHovered]         = bg_widget_hov;
  colors[ImGuiCol_ButtonActive]          = accent;

  // Headers (CollapsingHeader, TreeNode, Selectable, MenuItem)
  colors[ImGuiCol_Header]                = bg_widget;
  colors[ImGuiCol_HeaderHovered]         = accent;
  colors[ImGuiCol_HeaderActive]          = accent_act;

  // Tabs & Docking
  colors[ImGuiCol_Tab]                   = ImVec4(0.11f, 0.12f, 0.15f, 1.00f);
  colors[ImGuiCol_TabHovered]            = bg_widget_hov;
  colors[ImGuiCol_TabSelected]           = bg_window;
  colors[ImGuiCol_TabSelectedOverline]   = accent;
  colors[ImGuiCol_TabDimmed]             = bg_darkest;
  colors[ImGuiCol_TabDimmedSelected]     = ImVec4(0.12f, 0.13f, 0.16f, 1.00f);
  colors[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0.24f, 0.52f, 0.88f, 0.50f);

  colors[ImGuiCol_DockingPreview]        = ImVec4(0.24f, 0.52f, 0.88f, 0.45f);
  colors[ImGuiCol_DockingEmptyBg]        = bg_darkest;

  // Resize Grips
  colors[ImGuiCol_ResizeGrip]            = ImVec4(0.24f, 0.52f, 0.88f, 0.20f);
  colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.24f, 0.52f, 0.88f, 0.65f);
  colors[ImGuiCol_ResizeGripActive]      = accent;

  // Tables
  colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.16f, 0.18f, 0.22f, 1.00f);
  colors[ImGuiCol_TableBorderStrong]     = border;
  colors[ImGuiCol_TableBorderLight]      = ImVec4(0.19f, 0.21f, 0.26f, 1.00f);
  colors[ImGuiCol_TableRowBg]            = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
  colors[ImGuiCol_TableRowBgAlt]         = ImVec4(1.00f, 1.00f, 1.00f, 0.02f);

  // Misc
  colors[ImGuiCol_ModalWindowDimBg]      = ImVec4(0.05f, 0.06f, 0.08f, 0.65f);
  colors[ImGuiCol_NavCursor]             = accent_hov;
}

} // mole
