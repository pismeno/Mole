#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

namespace mole {

struct EditorContext;
  
class MaterialPanel : IEditorPanel {
public:
  explicit MaterialPanel(const EditorContext& context);
  ~MaterialPanel() override;

  Result<void> render(uint32_t dockspace_id) override;
private:
};
  
} // mole