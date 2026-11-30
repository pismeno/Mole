#include "editor/panels/asset_browser_panel.hpp"

#include <imgui.h>

#include "editor/asset_type_name.hpp"
#include "editor/project_assets.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

AssetBrowserPanel::AssetBrowserPanel(ProjectAssets* project_assets) : 
  project_assets(project_assets) {}
AssetBrowserPanel::~AssetBrowserPanel() = default;
  
Result<void> AssetBrowserPanel::render(uint32_t dockspace_id) {
  ImGui::Begin("Asset Browser");
  
  MOLE_TRY_ASSIGN(std::vector<AssetInfo> asset_infos, project_assets->get_all_cooked_assets());
  for (const AssetInfo& asset_info : asset_infos) {
    ImGui::Selectable((asset_info.file_name + " (" + asset_type_name(asset_info.asset.type) + " " + asset_info.asset.uuid.string_identifier() +
      ")##" + asset_info.asset.uuid.to_string()).c_str());
  }

  ImGui::End();
  return mole::ok();
}
  
} // mole