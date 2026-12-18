#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include <cstdint>
#include <memory>

#include "rendering/renderer_types.hpp"
#include "utils/result.hpp"

namespace mole {

class IImGuiBridge;
class IRenderer;
class MaterialDocument;
struct EditorContext;
struct MaterialContext;

/** @brief Renders the open material on a single quad into an offscreen target and shows it. */
class MaterialPreviewPanel : public IEditorPanel {
public:
  static constexpr const char* WINDOW_NAME = "Material Preview";

  static Result<std::unique_ptr<MaterialPreviewPanel>> create(const EditorContext& context, const MaterialContext& material_context);
  ~MaterialPreviewPanel() override;

  Result<void> render(uint32_t dockspace_id) override;
private:
  explicit MaterialPreviewPanel(const EditorContext& context, const MaterialContext& material_context);

  Result<void> render_preview();

  RenderTargetID preview_target;
  bool preview_rendered = false;

  MaterialDocument* material_document;

  IRenderer* renderer;
  IImGuiBridge* im_gui_bridge;
};

} // mole
