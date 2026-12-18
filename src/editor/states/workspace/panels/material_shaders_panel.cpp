#include "editor/states/workspace/panels/material_shaders_panel.hpp"

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/edit_material_command.hpp"
#include "editor/states/workspace/material_context.hpp"
#include "editor/states/workspace/material_document.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

MaterialShadersPanel::MaterialShadersPanel(const EditorContext& context, const MaterialContext& material_context) :
  material_document(material_context.material_document),
  command_history(material_context.command_history),
  material_pool(context.resources_context->material_pool),
  asset_manager(context.resources_context->asset_manager) {}

Result<void> MaterialShadersPanel::render(uint32_t dockspace_id) {
  ImGui::SetNextWindowDockID(dockspace_id, ImGuiCond_FirstUseEver);
  ImGuiPanelScope panel{WINDOW_NAME};
  if (panel) {
    MOLE_TRY(render_shaders());
  }
  return mole::ok();
}

Result<void> MaterialShadersPanel::render_shaders() {
  const std::string_view path = material_document->get_relative_asset_path();
  // Copied: the pool calls below invalidate the reference
  MOLE_TRY_ASSIGN(const Material& pooled, material_pool->get(material_document->get_material_id()), "material {}", path);
  const Material material = pooled;

  AssetRef vertex{
    .uuid = material.vertex_shader.get_uuid(),
    .type = EAssetType::VertexShader
  };
  AssetRef fragment{
    .uuid = material.fragment_shader.get_uuid(),
    .type = EAssetType::FragmentShader
  };
  // A changed field already holds a complete UUID (typed or dropped), so it applies right away as one undo step
  const bool vertex_changed = asset_ref_input("Vertex", vertex).changed;
  const bool fragment_changed = asset_ref_input("Fragment", fragment).changed;
  if (!vertex_changed && !fragment_changed) return mole::ok();

  Material after = material;
  if (vertex_changed) {
    after.vertex_shader = {};
    if (!vertex.uuid.is_nil()) {
      MOLE_TRY_ASSIGN(after.vertex_shader, asset_manager->acquire<VertexShaderAsset>(vertex.uuid), "vertex shader {}", vertex.uuid.to_string());
    }
  }
  if (fragment_changed) {
    after.fragment_shader = {};
    if (!fragment.uuid.is_nil()) {
      MOLE_TRY_ASSIGN(after.fragment_shader, asset_manager->acquire<FragmentShaderAsset>(fragment.uuid), "fragment shader {}", fragment.uuid.to_string());
    }
  }

  MOLE_TRY(command_history->push(std::make_unique<EditMaterialCommand>(material_pool, material_document->get_uuid(), material, std::move(after))), "material {}", path);
  return mole::ok();
}

} // mole
