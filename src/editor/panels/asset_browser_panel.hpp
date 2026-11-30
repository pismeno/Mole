#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>
#include <vector>

#include "utils/result.hpp"

namespace mole {

class ProjectAssets;
struct AssetInfo;
  
class AssetBrowserPanel : public IEditorPanel {
public:
  explicit AssetBrowserPanel(const ProjectAssets* project_assets);
  ~AssetBrowserPanel() override;

  Result<void> render(uint32_t dockspace_id) override;
private:
  const ProjectAssets* project_assets;
  std::vector<AssetInfo> cached_asset_infos;
  uint32_t seen_assets_revision = UINT32_MAX; // forces the first scan
};
  
} // mole