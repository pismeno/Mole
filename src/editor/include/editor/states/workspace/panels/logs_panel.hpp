#pragma once

#include "editor/editor_log.hpp"
#include "editor/states/workspace/ieditor_panel.hpp"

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
  Result<void> render_filters(uint32_t dockspace_id);

  std::vector<EditorLogLine> lines;
  std::optional<ELogLevel> level_filter;
  std::string log_text;
  bool log_text_dirty = true;

  EditorLog* editor_log;
};

} // mole
