#include "editor/im_gui_modals.hpp"

#include <imgui.h>

namespace mole {

void center_next_modal() {
  // BeginPopupModal centers only on first use, and that position is saved to the ini file
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
}

void close_modal_on_outside_click() {
  // Modals don't close on an outside click by themselves, only non-modal popups do. The modal blocks input behind it,
  // so the click only dismisses it.
  if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) return;
  if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) return;
  // A popup opened from inside the modal (a combo's dropdown) lies outside its rect but belongs to it
  if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) return;
  ImGui::CloseCurrentPopup();
}

} // mole
