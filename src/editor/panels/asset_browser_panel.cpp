#include "editor/panels/asset_browser_panel.hpp"

#include <cstdint>
#include <string>

#include <imgui.h>

#include "editor/asset_tree.hpp"
#include "editor/asset_type_name.hpp"
#include "editor/project_assets.hpp"
#include "editor/im_gui_reflector.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

std::string gen_asset_node_name(const AssetTree& tree, uint32_t file, const AssetRef& asset) {
  return tree.files[file].name + " (" + asset_type_name(asset.type) + " " + asset.uuid.string_identifier() + ")##" + asset.uuid.to_string();
}

void draw_folder(const AssetTree& tree, uint32_t folder_index);

/** @brief Draws a folder's subfolders as tree nodes, followed by the cooked assets of its files. */
void draw_folder_contents(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  for (uint32_t child = folder.first_child; child < folder.first_child + folder.child_count; ++child) {
    draw_folder(tree, child);
  }
  for (uint32_t file = folder.first_file; file < folder.first_file + folder.file_count; ++file) {
    for (const AssetRef& asset : tree.cooked_of(file)) {
      ImGui::Selectable(gen_asset_node_name(tree, file, asset).c_str());
      if (ImGui::BeginDragDropSource()) {
        AssetDragPayload payload{
          .uuid = asset.uuid,
          .type = asset.type
        };
        ImGui::SetDragDropPayload(ASSET_DRAG_PAYLOAD_TYPE, &payload, sizeof(payload));
        ImGui::Text("%s", tree.files[file].name.c_str());
        ImGui::EndDragDropSource();
      }
    }
  }
}

/** @brief Draws a non-root folder as a tree node. Names repeat across folders, so the unique path goes into the ID. */
void draw_folder(const AssetTree& tree, uint32_t folder_index) {
  const AssetFolder& folder = tree.folders[folder_index];
  std::string label = folder.name + "##" + folder.path;
  if (!ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth)) return;

  draw_folder_contents(tree, folder_index);
  ImGui::TreePop();
}

} // namespace

AssetBrowserPanel::AssetBrowserPanel(const ProjectAssets* project_assets) :
  project_assets(project_assets) {}
AssetBrowserPanel::~AssetBrowserPanel() = default;

Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  if (ImGui::Begin("Asset Browser")) {
    const AssetTree& tree = project_assets->get_tree();
    // The root itself isn't shown, its contents are listed at the top level
    if (!tree.folders.empty()) draw_folder_contents(tree, AssetTree::ROOT);
  }
  ImGui::End();
  return mole::ok();
}

} // mole