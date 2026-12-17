#include "editor/states/workspace/panels/asset_browser_panel.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "editor/actions/action.hpp"
#include "editor/states/workspace/asset_tree.hpp"
#include "editor/asset_type_name.hpp"
#include "editor/states/workspace/context_menus.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "resources/asset_types.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr int LEAF_ROW_FLAGS = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;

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

AssetBrowserPanel::AssetBrowserPanel(const EditorContext& context, ProjectAssets* project_assets, CommandHistory* asset_history, IWorkspaceDialogs* workspace_dialogs, ISceneSwitcher* scene_switcher) :
  project_assets(project_assets),
  asset_history(asset_history),
  workspace_dialogs(workspace_dialogs),
  scene_switcher(scene_switcher),
  editor_context(&context),
  action_registry(context.action_registry) {}

AssetBrowserPanel::~AssetBrowserPanel() = default;

ActionContext AssetBrowserPanel::make_action_context(std::string_view asset_path, const AssetRef& asset) const {
  return ActionContext{
    .editor_context = *editor_context,
    .project_assets = project_assets,
    .scene_context = nullptr,
    .asset_history = asset_history,
    .workspace_dialogs = workspace_dialogs,
    .scene_switcher = scene_switcher,
    .asset_path = asset_path,
    .asset = asset
  };
}

Result<void> AssetBrowserPanel::render_context_menu(std::string_view asset_path, const AssetRef& asset) {
  // BeginPopupContextItem acts on the last item, which must have an ID: call it before draw_status (TextDisabled has none)
  if (ImGuiPopupContextItemScope popup{}) {
    MOLE_TRY(render_asset_menu(*action_registry, make_action_context(asset_path, asset)), "asset {}", asset_path);
  }
  return mole::ok();
}

Result<void> AssetBrowserPanel::draw_cooked_asset_row(const AssetTree& tree, uint32_t file, const AssetRef& asset) {
  const std::string type_name = asset_type_name(asset.type);
  const std::string label = type_name + "##" + asset.uuid.to_string();
  ImGuiTreeNodeScope asset_node(label.c_str(), LEAF_ROW_FLAGS);
  draw_asset_drag_source(asset, tree.files[file].name + " (" + type_name + ")");
  // The menu acts on this asset and the source file it was cooked from
  MOLE_TRY(render_context_menu(tree.file_path(file), asset));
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
    MOLE_TRY(render_context_menu(path, cooked[0]));
    draw_status((asset_type_name(cooked[0].type) + " " + cooked[0].uuid.string_identifier()).c_str());
    return mole::ok();
  }

  if (cooked.size() > 1) {
    // Not an if-scope: the status must also show for a collapsed node, and TreePop must follow the children
    ImGuiTreeNodeScope file_node(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow);
    FirstFailure failures;
    // Several assets: the file row stands for none of them, each child row carries its own
    failures.keep(render_context_menu(path, AssetRef{}));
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
  MOLE_TRY(render_context_menu(path, AssetRef{}));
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
  failures.keep(render_context_menu(folder.path, AssetRef{}));
  if (folder_node) failures.keep(draw_folder_contents(tree, folder_index));
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  ImGuiPanelScope window{"Asset Browser"};
  if (window) {
    const AssetTree& tree = project_assets->get_tree();
    // The root itself isn't shown, its contents are listed at the top level
    if (!tree.folders.empty()) {
      MOLE_TRY(draw_folder_contents(tree, AssetTree::ROOT));
    }
  }
  return mole::ok();
}

} // mole
