#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include <cstdint>

#include "utils/result.hpp"

namespace mole {

class AssetManager;
class CommandHistory;
class MaterialDocument;
class MaterialPool;
struct EditorContext;
struct MaterialContext;

/** @brief Sets the open material's vertex and fragment shader with the editor's asset fields (UUID input or drag and drop). */
class MaterialShadersPanel : public IEditorPanel {
public:
  static constexpr const char* WINDOW_NAME = "Material Shaders";

  explicit MaterialShadersPanel(const EditorContext& context, const MaterialContext& material_context);

  Result<void> render(uint32_t dockspace_id) override;
private:
  Result<void> render_shaders();

  MaterialDocument* material_document;
  CommandHistory* command_history;

  MaterialPool* material_pool;
  AssetManager* asset_manager;
};

} // mole
