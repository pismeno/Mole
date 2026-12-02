#pragma once

#include "editor/ieditor_panel.hpp"

#include <cstdint>

#include "utils/result.hpp"

namespace mole {

class ProjectAssets;
  
class AssetBrowserPanel : public IEditorPanel {
public:
  explicit AssetBrowserPanel(const ProjectAssets* project_assets);
  ~AssetBrowserPanel() override;

  Result<void> render(uint32_t dockspace_id) override;
private:
  const ProjectAssets* project_assets;
};
  
} // mole