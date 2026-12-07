#pragma once

#include "editor/editor_log.hpp"
#include "editor/ieditor_panel.hpp"

#include <cstdint>
#include <vector>

#include "utils/result.hpp"

namespace mole {

struct EditorContext;
  
class LogsPanel : public IEditorPanel {
public:
  explicit LogsPanel(const EditorContext& context);

  Result<void> render(uint32_t dockspace_id) override;
private:
  std::vector<EditorLogLine> lines;
  
  EditorLog* editor_log;
};
  
} // mole