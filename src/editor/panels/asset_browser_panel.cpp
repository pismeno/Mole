#include "editor/panels/asset_browser_panel.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/asset_actions.hpp"
#include "editor/asset_tree.hpp"
#include "editor/asset_type_name.hpp"
#include "editor/context_menus.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/project_assets.hpp"
#include "resources/asset_types.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr int LEAF_ROW_FLAGS = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
constexpr const char* RENAME_POPUP = "Rename Asset";
constexpr float DIALOG_INPUT_WIDTH = 300.0f;

/** @brief Last element of a '/'-separated asset path. */
std::string_view entry_name(std::string_view path) {
  const size_t slash = path.rfind('/');
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

/** @brief Draws dimmed status text after the last item on the same line, as the row's second column. */
void draw_status(const char* text) {
  ImGui::SameLine();
  ImGui::TextDisabled("%s", text);
}

/** @brief Makes the last submitted item a drag source for one cooked asset. Must follow the row's item directly. */
void draw_asset_drag_source(const AssetRef& asset, const std::string& preview) {
  if (ImGuiDragDropSourceScope source{}) {
    AssetDragPayload payload{
      .uuid = asset.uuid,
      .type = asset.type
    };
    ImGui::SetDragDropPayload(ASSET_DRAG_PAYLOAD_TYPE, &payload, sizeof(payload));
    ImGui::TextUnformatted(preview.c_str());
  }
}

} // anonymous

AssetBrowserPanel::AssetBrowserPanel(const EditorContext& context, ProjectAssets* project_assets, CommandHistory* asset_history) :
  project_assets(project_assets),
  asset_history(asset_history),
  editor_context(&context),
  action_registry(context.action_registry) {}

AssetBrowserPanel::~AssetBrowserPanel() = default;

ActionContext AssetBrowserPanel::make_action_context(std::string_view asset_path) const {
  return ActionContext{
    .editor_context = *editor_context,
    .project_assets = project_assets,
    .scene_context = nullptr,
    .asset_history = asset_history,
    .asset_path = asset_path
  };
}

Result<void> AssetBrowserPanel::render_context_menu(std::string_view asset_path) {
  // BeginPopupContextItem acts on the last item, which must have an ID: call it before draw_status (TextDisabled has none)
  if (ImGuiPopupContextItemScope popup{}) {
    MOLE_TRY_ASSIGN(EAssetMenuRequest request, render_asset_menu(*action_registry, make_action_context(asset_path)), "asset {}", asset_path);
    if (request != EAssetMenuRequest::NONE) {
      requested_dialog = request;
      dialog_target = std::string(asset_path);
    }
  }
  return mole::ok();
}

Result<void> AssetBrowserPanel::render_rename_dialog() {
  const std::string_view current_name = entry_name(dialog_target);
  switch (requested_dialog) {
    case EAssetMenuRequest::NONE:
      break;
    case EAssetMenuRequest::RENAME: {
      // Prefilled with the current name
      size_t length = std::min(current_name.size(), rename_buffer.size() - 1);
      std::copy_n(current_name.data(), length, rename_buffer.data());
      rename_buffer[length] = '\0';
      ImGui::OpenPopup(RENAME_POPUP);
      break;
    }
  }
  requested_dialog = EAssetMenuRequest::NONE;

  if (ImGuiPopupModalScope modal{RENAME_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize}) {
    ImGui::Text("Rename '%s' to:", dialog_target.c_str());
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
      if (new_name != current_name) {
        ActionContext context = make_action_context(dialog_target);
        context.new_name = new_name;
        MOLE_TRY(action_registry->queue_action(ASSET_RENAME, context), "asset {}", dialog_target);
      }
    }
  }
  return mole::ok();
}

Result<void> AssetBrowserPanel::draw_cooked_asset_row(const AssetTree& tree, uint32_t file, const AssetRef& asset) {
  const std::string type_name = asset_type_name(asset.type);
  const std::string label = type_name + "##" + asset.uuid.to_string();
  ImGuiTreeNodeScope asset_node(label.c_str(), LEAF_ROW_FLAGS);
  draw_asset_drag_source(asset, tree.files[file].name + " (" + type_name + ")");
  // The menu acts on the source file the asset was cooked from
  MOLE_TRY(render_context_menu(tree.file_path(file)));
  draw_status(asset.uuid.string_identifier().c_str());
  return mole::ok();
}

Result<void> AssetBrowserPanel::draw_file_row(const AssetTree& tree, uint32_t file) {
  const AssetFile& asset_file = tree.files[file];
  const std::string path = tree.file_path(file);
  // File names repeat across folders, so the unique path goes into the ID
  const std::string label = asset_file.name + "##" + path;
  std::span<const AssetRef> cooked = tree.cooked_of(file);

  if (cooked.size() == 1) {
    ImGuiTreeNodeScope file_node(label.c_str(), LEAF_ROW_FLAGS);
    // Drag and drop and the context menu must follow the tree node directly, they act on the last submitted item
    draw_asset_drag_source(cooked[0], asset_file.name);
    MOLE_TRY(render_context_menu(path));
    draw_status((asset_type_name(cooked[0].type) + " " + cooked[0].uuid.string_identifier()).c_str());
    return mole::ok();
  }

  if (cooked.size() > 1) {
    // Not an if-scope: the status must also show for a collapsed node, and TreePop must follow the children
    ImGuiTreeNodeScope file_node(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow);
    FirstFailure failures;
    failures.keep(render_context_menu(path));
    draw_status((std::to_string(cooked.size()) + " assets").c_str());
    if (file_node) {
      for (const AssetRef& asset : cooked) {
        failures.keep(draw_cooked_asset_row(tree, file, asset));
      }
    }
    MOLE_TRY(std::move(failures).take());
    return mole::ok();
  }

  {
    ImGuiStyleColorScope dimmed(ImGuiCol_Text, ImGui::GetColorU32(ImGuiCol_TextDisabled));
    ImGuiTreeNodeScope file_node(label.c_str(), LEAF_ROW_FLAGS);
  }
  // After the dimmed scope, so the menu text isn't dimmed too
  MOLE_TRY(render_context_menu(path));
  const char* status = "";
  switch (asset_file.state) {
    case EAssetFileState::META_READY: status = "no assets"; break;
    case EAssetFileState::PENDING_META: status = "no .meta"; break;
    case EAssetFileState::INVALID_META: status = "invalid .meta"; break;
  }
  draw_status(status);
  return mole::ok();
}

Result<void> AssetBrowserPanel::draw_folder_contents(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  FirstFailure failures;
  for (uint32_t child = folder.first_child; child < folder.first_child + folder.child_count; ++child) {
    failures.keep(draw_folder(tree, child));
  }
  for (uint32_t file = folder.first_file; file < folder.first_file + folder.file_count; ++file) {
    failures.keep(draw_file_row(tree, file));
  }
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> AssetBrowserPanel::draw_folder(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  std::string label = folder.name + "##" + folder.path;
  // Not an if-scope: the context menu must also open on a collapsed folder
  ImGuiTreeNodeScope folder_node(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
  FirstFailure failures;
  failures.keep(render_context_menu(folder.path));
  if (folder_node) failures.keep(draw_folder_contents(tree, folder_index));
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  ImGuiPanelScope window{"Asset Browser"};
  FirstFailure failures;
  if (window) {
    const AssetTree& tree = project_assets->get_tree();
    // The root itself isn't shown, its contents are listed at the top level
    if (!tree.folders.empty()) {
      failures.keep(draw_folder_contents(tree, AssetTree::ROOT));
    }
  }
  // Also while the window is collapsed or a hidden tab, so an open modal keeps being drawn
  failures.keep(render_rename_dialog());
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

} // mole
