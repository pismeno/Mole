#include "editor/panels/asset_browser_panel.hpp"

#include <cstdint>

#include <imgui.h>

#include "editor/asset_tree.hpp"
#include "editor/asset_type_name.hpp"
#include "editor/project_assets.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

AssetBrowserPanel::AssetBrowserPanel(const ProjectAssets* project_assets) : 
  project_assets(project_assets) {}
AssetBrowserPanel::~AssetBrowserPanel() = default;
  
Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  if (ImGui::Begin("Asset Browser")) {
    const AssetTree& tree = project_assets->get_tree();
    for (uint32_t file = 0; file < tree.files.size(); ++file) {
      for (const AssetRef& asset : tree.cooked_of(file)) {
        ImGui::Selectable((tree.files[file].name + " (" + asset_type_name(asset.type) + " " + asset.uuid.string_identifier() + ")##" + asset.uuid.to_string()).c_str());
      }
    }
  }
  ImGui::End();
  return mole::ok();
}
  
} // mole