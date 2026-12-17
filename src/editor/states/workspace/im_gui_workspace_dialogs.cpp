#include "editor/states/workspace/im_gui_workspace_dialogs.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/rename_asset_command.hpp"
#include "editor/im_gui_scopes.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr const char* RENAME_POPUP = "Rename Asset";
constexpr float DIALOG_INPUT_WIDTH = 300.0f;

/** @brief Last element of a '/'-separated asset path. */
std::string_view entry_name(std::string_view path) {
  const size_t slash = path.rfind('/');
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

} // anonymous

ImGuiWorkspaceDialogs::ImGuiWorkspaceDialogs(ProjectAssets* project_assets, CommandHistory* asset_history) :
  project_assets(project_assets),
  asset_history(asset_history) {}

void ImGuiWorkspaceDialogs::request_rename_asset(std::string path) {
  requested_rename = std::move(path);
}

Result<void> ImGuiWorkspaceDialogs::render() {
  // OpenPopup and BeginPopupModal are both called here, so they always share the same ID stack
  if (requested_rename) {
    rename_target = std::move(*requested_rename);
    requested_rename.reset();
    // Prefilled with the current name
    const std::string_view current_name = entry_name(rename_target);
    size_t length = std::min(current_name.size(), rename_buffer.size() - 1);
    std::copy_n(current_name.data(), length, rename_buffer.data());
    rename_buffer[length] = '\0';
    ImGui::OpenPopup(RENAME_POPUP);
  }

  if (ImGuiPopupModalScope modal{RENAME_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize}) {
    ImGui::Text("Rename '%s' to:", rename_target.c_str());
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(DIALOG_INPUT_WIDTH);
    const bool submitted = ImGui::InputText("##new_name", rename_buffer.data(), rename_buffer.size(), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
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
      // An unchanged name would only add an undo step that does nothing
      if (new_name != entry_name(rename_target)) {
        MOLE_TRY(asset_history->push(std::make_unique<RenameAssetCommand>(project_assets, rename_target, std::string(new_name))), "renaming {} to {}", rename_target, new_name);
      }
    }
  }
  return mole::ok();
}

} // mole
