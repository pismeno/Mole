#pragma once

#include "editor/states/workspace/ieditor_panel.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "rendering/material_shader_layout.hpp"
#include "resources/material.hpp"
#include "utils/result.hpp"

namespace mole {

class AssetManager;
class CommandHistory;
class MaterialDocument;
class MaterialPool;
class MaterialShaderLayoutRegistry;
class ProjectAssets;
struct EditorContext;
struct MaterialContext;

/**
 * @brief Edits the open material's properties, with widgets picked from each value's type. Drags preview live in the
 * pool and become one undo step when released. Warns about properties the fragment shader doesn't use or has a slot of
 * another size for, and offers to add the properties the shader has but the material lacks.
 */
class MaterialPropertiesPanel : public IEditorPanel {
public:
  static constexpr const char* WINDOW_NAME = "Material Properties";

  explicit MaterialPropertiesPanel(const EditorContext& context, const MaterialContext& material_context, ProjectAssets* project_assets);

  Result<void> render(uint32_t dockspace_id) override;
private:
  Result<void> render_properties();
  /** @brief One row; material is the frame's snapshot, layout nullptr when the shader layout is unavailable. */
  Result<void> render_property(const Material& material, const std::string& name, const MaterialProperty& value, const MaterialShaderLayout* layout);
  Result<void> render_texture(const Material& material, const std::string& name, const AssetHandle<ImageAsset>& texture);
  Result<void> render_add_property(const Material& material, const MaterialShaderLayout* layout);

  Result<void> add_property(const Material& material, std::string name, EMaterialPropertyType type);
  /** @brief Pushes one undoable edit, which also applies after to the pool. */
  Result<void> push_edit(Material before, Material after);
  /** @brief Turns a finished live edit (no item active anymore) into one undo step. */
  Result<void> commit_pending_edit();

  /** @brief Material as it was before the live edit in progress, set while a widget is being edited. */
  std::optional<Material> pending_before;
  /** @brief Whether the live edit in progress changed anything yet; a click without a drag pushes nothing. */
  bool pending_changed = false;
  std::array<char, 128> new_property_name{};
  EMaterialPropertyType new_property_type = EMaterialPropertyType::Float;

  MaterialDocument* material_document;
  CommandHistory* command_history;

  MaterialPool* material_pool;
  MaterialShaderLayoutRegistry* material_shader_layout_registry;
  AssetManager* asset_manager;
  ProjectAssets* project_assets;
};

} // mole
