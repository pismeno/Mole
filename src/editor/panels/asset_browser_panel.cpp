#include "editor/panels/asset_browser_panel.hpp"

#include <cstdint>
#include <utility>
#include <vector>

#include <imgui.h>

#include "editor/asset_type_name.hpp"
#include "editor/project_assets.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

AssetBrowserPanel::AssetBrowserPanel(const ProjectAssets* project_assets) : 
  project_assets(project_assets) {}
AssetBrowserPanel::~AssetBrowserPanel() = default;
  
Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  Result<void> result = mole::ok();
  if (ImGui::Begin("Asset Browser")) {
    if (project_assets->get_revision() != seen_assets_revision) {
      // Update first so a failed scan isn't retried (and logged) every frame
      seen_assets_revision = project_assets->get_revision();
      auto r_asset_infos = project_assets->get_all_cooked_assets();
      if (r_asset_infos) {
        cached_asset_infos = std::move(r_asset_infos).value();
      } else {
        result = mole::fail("Failed to list project assets: " + r_asset_infos.error());
      }
    }

    for (const AssetInfo& asset_info : cached_asset_infos) {
      ImGui::Selectable((asset_info.file_name + " (" + asset_type_name(asset_info.asset.type) + " " + asset_info.asset.uuid.string_identifier() +
        ")##" + asset_info.asset.uuid.to_string()).c_str());
    }
  }
  ImGui::End();
  return result;
}
  
} // mole