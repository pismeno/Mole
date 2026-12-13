#include "editor/panels/asset_browser_panel.hpp"

#include <cstdint>
#include <span>
#include <string>

#include <imgui.h>

#include "editor/asset_tree.hpp"
#include "editor/asset_type_name.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/project_assets.hpp"
#include "resources/asset_types.hpp"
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

/** @brief Draws one cooked asset of a file that has several, as a draggable leaf row. */
void draw_cooked_asset_row(const AssetTree& tree, uint32_t file, const AssetRef& asset) {
  const std::string type_name = asset_type_name(asset.type);
  const std::string label = type_name + "##" + asset.uuid.to_string();
  ImGuiTreeNodeScope asset_node(label.c_str(), LEAF_ROW_FLAGS);
  draw_asset_drag_source(asset, tree.files[file].name + " (" + type_name + ")");
  draw_status(asset.uuid.string_identifier().c_str());
}

/**
 * @brief Draws one source file. A single cooked asset is merged into the file row, several become child rows of an
 * expandable node, and none gives a dimmed row whose status says why.
 */
void draw_file_row(const AssetTree& tree, uint32_t file) {
  const AssetFile& asset_file = tree.files[file];
  // File names repeat across folders, so the unique path goes into the ID
  const std::string label = asset_file.name + "##" + tree.file_path(file);
  std::span<const AssetRef> cooked = tree.cooked_of(file);

  if (cooked.size() == 1) {
    ImGuiTreeNodeScope file_node(label.c_str(), LEAF_ROW_FLAGS);
    // Drag and drop must follow the tree node directly, it acts on the last submitted item
    draw_asset_drag_source(cooked[0], asset_file.name);
    draw_status((asset_type_name(cooked[0].type) + " " + cooked[0].uuid.string_identifier()).c_str());
    return;
  }

  if (cooked.size() > 1) {
    // Not an if-scope: the status must also show for a collapsed node, and TreePop must follow the children
    ImGuiTreeNodeScope file_node(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow);
    draw_status((std::to_string(cooked.size()) + " assets").c_str());
    if (file_node) {
      for (const AssetRef& asset : cooked) {
        draw_cooked_asset_row(tree, file, asset);
      }
    }
    return;
  }

  {
    ImGuiStyleColorScope dimmed(ImGuiCol_Text, ImGui::GetColorU32(ImGuiCol_TextDisabled));
    ImGuiTreeNodeScope file_node(label.c_str(), LEAF_ROW_FLAGS);
  }
  const char* status = "";
  switch (asset_file.state) {
    case EAssetFileState::META_READY: status = "no assets"; break;
    case EAssetFileState::PENDING_META: status = "no .meta"; break;
    case EAssetFileState::INVALID_META: status = "invalid .meta"; break;
  }
  draw_status(status);
}

void draw_folder(const AssetTree& tree, uint32_t folder_index);

/** @brief Draws a folder's subfolders as tree nodes, followed by one row per source file. */
void draw_folder_contents(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  for (uint32_t child = folder.first_child; child < folder.first_child + folder.child_count; ++child) {
    draw_folder(tree, child);
  }
  for (uint32_t file = folder.first_file; file < folder.first_file + folder.file_count; ++file) {
    draw_file_row(tree, file);
  }
}

/** @brief Draws a non-root folder as a tree node. Names repeat across folders, so the unique path goes into the ID. */
void draw_folder(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  std::string label = folder.name + "##" + folder.path;
  ImGuiTreeNodeScope folder_node(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
  if (folder_node) draw_folder_contents(tree, folder_index);
}

} // anonymous

AssetBrowserPanel::AssetBrowserPanel(const ProjectAssets* project_assets) :
  project_assets(project_assets) {}
AssetBrowserPanel::~AssetBrowserPanel() = default;

Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  ImGuiPanelScope window{"Asset Browser"};
  if (window) {
    const AssetTree& tree = project_assets->get_tree();
    // The root itself isn't shown, its contents are listed at the top level
    if (!tree.folders.empty()) draw_folder_contents(tree, AssetTree::ROOT);
  }
  return mole::ok();
}

} // mole
