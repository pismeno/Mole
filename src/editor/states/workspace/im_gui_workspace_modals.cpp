#include "editor/states/workspace/im_gui_workspace_modals.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <imgui.h>

#include "editor/im_gui_modals.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/rename_asset_command.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr const char* RENAME_POPUP = "Rename Asset";
constexpr const char* CONFIRMATION_POPUP = "Confirmation";
constexpr float MODAL_INPUT_WIDTH = 300.0f;
constexpr float EXTENSION_INPUT_WIDTH = 100.0f;

/** @brief Last element of a '/'-separated asset path. */
std::string_view entry_name(std::string_view path) {
  const size_t slash = path.rfind('/');
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

/**
 * @brief Splits a file name at its first '.', ignoring a leading one, so a multi-part extension stays whole:
 * "level.scene.json" -> {"level", ".scene.json"}, ".gitignore" -> {".gitignore", ""}.
 */
std::pair<std::string_view, std::string_view> split_extension(std::string_view file_name) {
  const size_t dot = file_name.find('.', 1);
  if (dot == std::string_view::npos) return {file_name, {}};
  return {file_name.substr(0, dot), file_name.substr(dot)};
}

/** @brief The extension as typed, with a leading '.' added if the user left it out. */
std::string normalized_extension(std::string_view extension) {
  if (extension.empty() || extension.front() == '.') return std::string(extension);
  return "." + std::string(extension);
}

/** @brief Extension for display in the confirmation text. */
std::string_view extension_label(std::string_view extension) {
  return extension.empty() ? "(none)" : extension;
}

/** @brief Copies text into a NUL-terminated edit buffer, truncated to fit. */
void fill_buffer(std::span<char> buffer, std::string_view text) {
  const size_t length = std::min(text.size(), buffer.size() - 1);
  std::copy_n(text.data(), length, buffer.data());
  buffer[length] = '\0';
}

} // anonymous

ImGuiWorkspaceModals::ImGuiWorkspaceModals(ProjectAssets* project_assets, CommandHistory* asset_history) :
  project_assets(project_assets),
  asset_history(asset_history) {}

void ImGuiWorkspaceModals::request_rename_asset(std::string path) {
  requested_rename = std::move(path);
}

void ImGuiWorkspaceModals::request_confirmation(std::string what, std::function<Result<void> ()> on_confirm) {
  requested_confirmation = {
    .what = what,
    .on_confirm = std::move(on_confirm)
  };
}

Result<void> ImGuiWorkspaceModals::render() {
  // OpenPopup and BeginPopupModal are both called here, so they always share the same ID stack
  if (requested_rename) {
    rename_target = std::move(*requested_rename);
    requested_rename.reset();
    MOLE_TRY_ASSIGN(const std::filesystem::path real_path, project_assets->get_real_path(rename_target), "opening the rename modal for {}", rename_target);
    // An entry that can't be checked is treated as a file; the rename itself reports the real failure
    std::error_code error;
    rename_target_is_folder = std::filesystem::is_directory(real_path, error);

    // Prefilled with the current name, the whole extension split off into its own field for files
    const std::string_view current_name = entry_name(rename_target);
    const auto [stem, extension] = rename_target_is_folder ? std::pair{current_name, std::string_view{}} : split_extension(current_name);
    rename_extension = extension;
    fill_buffer(rename_buffer, stem);
    fill_buffer(rename_extension_buffer, extension);
    ImGui::OpenPopup(RENAME_POPUP);
  }

  if (requested_confirmation) {
    confirmation = std::move(*requested_confirmation);
    requested_confirmation.reset();
    ImGui::OpenPopup(CONFIRMATION_POPUP);
  }

  MOLE_TRY(render_rename_modal());
  MOLE_TRY(render_confirmation_modal());
  
  return mole::ok();
}

Result<void> ImGuiWorkspaceModals::render_rename_modal() {
  center_next_modal();
  if (ImGuiPopupModalScope modal{RENAME_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove}) {
    close_modal_on_outside_click();
    ImGui::Text("Rename '%s' to:", rename_target.c_str());
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    constexpr ImGuiInputTextFlags input_flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll;
    ImGui::SetNextItemWidth(MODAL_INPUT_WIDTH);
    bool submitted = ImGui::InputText("##new_name", rename_buffer.data(), rename_buffer.size(), input_flags);
    if (!rename_target_is_folder) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(EXTENSION_INPUT_WIDTH);
      if (ImGui::InputText("##new_extension", rename_extension_buffer.data(), rename_extension_buffer.size(), input_flags)) submitted = true;
    }
    const std::string_view new_stem = rename_buffer.data();
    const std::string new_extension = normalized_extension(rename_extension_buffer.data());

    bool confirmed = submitted && !new_stem.empty();
    {
      ImGuiDisabledScope disabled(new_stem.empty());
      if (ImGui::Button("Rename")) confirmed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();

    if (confirmed) {
      ImGui::CloseCurrentPopup();
      const std::string new_name = std::string(new_stem) + new_extension;
      // An unchanged name would only add an undo step that does nothing
      if (new_name != entry_name(rename_target)) {
        if (new_extension != rename_extension) {
          // A new extension can change how the file is imported, so it is only renamed once the user confirms
          std::string what = std::format("Are you sure you want to change the extension of '{}' from '{}' to '{}'?", rename_target, extension_label(rename_extension), extension_label(new_extension));
          request_confirmation(std::move(what), [this, target = rename_target, new_name]() -> Result<void> { return push_rename(target, new_name); });
        } else {
          MOLE_TRY(push_rename(rename_target, new_name));
        }
      }
    }
  }

  return mole::ok();
}

Result<void> ImGuiWorkspaceModals::push_rename(const std::string& target, const std::string& new_name) {
  MOLE_TRY(asset_history->push(std::make_unique<RenameAssetCommand>(project_assets, target, new_name)), "renaming {} to {}", target, new_name);
  return mole::ok();
}

Result<void> ImGuiWorkspaceModals::render_confirmation_modal() {
  center_next_modal();
  if (ImGuiPopupModalScope modal{CONFIRMATION_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove}) {
    close_modal_on_outside_click();
    ImGui::TextUnformatted(confirmation.what.c_str());
    const bool confirmed = ImGui::Button("I'm sure");
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();

    if (confirmed) {
      ImGui::CloseCurrentPopup();
      MOLE_TRY(confirmation.on_confirm(), "Failed while calling on_confirm for '{}'", confirmation.what);
    }
  }

  return mole::ok();
}

} // mole
