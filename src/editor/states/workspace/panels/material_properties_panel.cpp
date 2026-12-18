#include "editor/states/workspace/panels/material_properties_panel.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/im_gui_reflector.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/asset_tree.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/commands/edit_material_command.hpp"
#include "editor/states/workspace/material_context.hpp"
#include "editor/states/workspace/material_document.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "rendering/material_packer.hpp"
#include "rendering/material_shader_layout.hpp"
#include "rendering/material_shader_layout_registry.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/failure_format.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr ImVec4 WARNING_COLOR{1.0f, 0.4f, 0.4f, 1.0f};
constexpr float DRAG_SPEED = 0.01f;

constexpr std::array ALL_PROPERTY_TYPES{
  EMaterialPropertyType::Float,
  EMaterialPropertyType::Int,
  EMaterialPropertyType::Vec2,
  EMaterialPropertyType::Vec3,
  EMaterialPropertyType::Vec4,
  EMaterialPropertyType::Texture
};

const char* property_type_name(EMaterialPropertyType type) {
  switch (type) {
    case EMaterialPropertyType::Float: return "Float";
    case EMaterialPropertyType::Int: return "Int";
    case EMaterialPropertyType::Vec2: return "Vec2";
    case EMaterialPropertyType::Vec3: return "Vec3";
    case EMaterialPropertyType::Vec4: return "Vec4";
    case EMaterialPropertyType::Texture: return "Texture";
  }
  return "?";
}

/** @brief The value a newly added property starts with: zero, or a null texture. */
MaterialProperty zero_property(EMaterialPropertyType type) {
  switch (type) {
    case EMaterialPropertyType::Float: return 0.0f;
    case EMaterialPropertyType::Int: return 0;
    case EMaterialPropertyType::Vec2: return glm::vec2(0.0f);
    case EMaterialPropertyType::Vec3: return glm::vec3(0.0f);
    case EMaterialPropertyType::Vec4: return glm::vec4(0.0f);
    case EMaterialPropertyType::Texture: return AssetHandle<ImageAsset>{};
  }
  return 0.0f;
}

/** @brief A guess for a shader slot the material lacks; the slot only tells its size, so 4 bytes reads as Float. */
EMaterialPropertyType type_for_slot_size(uint32_t size) {
  switch (size) {
    case 8: return EMaterialPropertyType::Vec2;
    case 12: return EMaterialPropertyType::Vec3;
    case 16: return EMaterialPropertyType::Vec4;
    default: return EMaterialPropertyType::Float; // plain integer, covers 4 and every unexpected size
  }
}

/** @brief Draws the widget for a non-texture value and returns whether it changed. */
bool render_value_widget(const char* label, MaterialProperty& value) {
  return std::visit([&](auto& v) -> bool {
    using T = std::decay_t<decltype(v)>;
    if constexpr (std::is_same_v<T, float>) {
      return ImGui::DragFloat(label, &v, DRAG_SPEED);
    } else if constexpr (std::is_same_v<T, int>) {
      return ImGui::DragInt(label, &v);
    } else if constexpr (std::is_same_v<T, glm::vec2>) {
      return ImGui::DragFloat2(label, glm::value_ptr(v), DRAG_SPEED);
    } else if constexpr (std::is_same_v<T, glm::vec3>) {
      return ImGui::DragFloat3(label, glm::value_ptr(v), DRAG_SPEED);
    } else if constexpr (std::is_same_v<T, glm::vec4>) {
      return ImGui::ColorEdit4(label, glm::value_ptr(v), ImGuiColorEditFlags_Float);
    } else {
      return false; // textures have their own row
    }
  }, value);
}

std::vector<std::string> sorted_property_names(const Material& material) {
  std::vector<std::string> names;
  names.reserve(material.properties.size());
  for (const auto& [name, value] : material.properties) {
    names.push_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

} // anonymous

MaterialPropertiesPanel::MaterialPropertiesPanel(const EditorContext& context, const MaterialContext& material_context, ProjectAssets* project_assets) :
  material_document(material_context.material_document),
  command_history(material_context.command_history),
  material_pool(context.resources_context->material_pool),
  material_shader_layout_registry(context.rendering_context->material_shader_layout_registry),
  asset_manager(context.resources_context->asset_manager),
  project_assets(project_assets) {}

Result<void> MaterialPropertiesPanel::render(uint32_t dockspace_id) {
  ImGui::SetNextWindowDockID(dockspace_id, ImGuiCond_FirstUseEver);
  {
    ImGuiPanelScope panel{WINDOW_NAME};
    if (panel) {
      MOLE_TRY(render_properties());
    }
  }
  // Also when the window is collapsed: a pending edit must not wait for the window to open again
  MOLE_TRY(commit_pending_edit());
  return mole::ok();
}

Result<void> MaterialPropertiesPanel::render_properties() {
  const std::string_view path = material_document->get_relative_asset_path();
  // Copied: the pool calls below invalidate the reference
  MOLE_TRY_ASSIGN(const Material& pooled, material_pool->get(material_document->get_material_id()), "material {}", path);
  const Material material = pooled;

  std::optional<MaterialShaderLayout> layout;
  if (!material.fragment_shader.is_valid()) {
    ImGui::TextDisabled("No fragment shader: properties aren't checked against a shader");
  } else {
    auto r_layout = material_shader_layout_registry->get(material.fragment_shader);
    if (r_layout) {
      layout = std::move(r_layout).value();
    } else {
      // Documented display path: the failure is shown here every frame instead of being logged every frame
      ImGui::TextColored(WARNING_COLOR, "Can't read the fragment shader's layout:");
      ImGui::TextWrapped("%s", format_failure(r_layout.failure()).c_str());
    }
  }
  const MaterialShaderLayout* layout_ptr = layout ? &*layout : nullptr;

  if (material.properties.empty()) {
    ImGui::TextDisabled("No properties");
  }
  for (const std::string& name : sorted_property_names(material)) {
    MOLE_TRY(render_property(material, name, material.properties.find(name)->second, layout_ptr), "property {}", name);
  }

  MOLE_TRY(render_add_property(material, layout_ptr));
  return mole::ok();
}

Result<void> MaterialPropertiesPanel::render_property(const Material& material, const std::string& name, const MaterialProperty& value, const MaterialShaderLayout* layout) {
  ImGuiIdScope id_scope{name.c_str()};

  if (const auto* texture = std::get_if<AssetHandle<ImageAsset>>(&value)) {
    MOLE_TRY(render_texture(material, name, *texture));
  } else {
    MaterialProperty edited = value;
    const bool changed = render_value_widget(name.c_str(), edited);

    // The live edit starts with the snapshot from before it; a change without activation (e.g. in the color picker
    // popup) starts one too
    if ((ImGui::IsItemActivated() || changed) && !pending_before) {
      pending_before = material;
    }
    if (changed) {
      pending_changed = true;
      MOLE_TRY(material_pool->set_property(material_document->get_material_id(), name, std::move(edited))); // live preview
    }
  }

  if (layout) {
    auto it = layout->properties.find(name);
    if (it == layout->properties.end()) {
      ImGui::SameLine();
      ImGui::TextDisabled("(unused by shader)");
    } else if (MaterialPacker::packed_size(value) != it->second.size) {
      // The same mismatch the packer skips, so this property has no effect until it is fixed
      ImGui::SameLine();
      ImGui::TextColored(WARNING_COLOR, "(type doesn't match shader: %u bytes)", it->second.size);
    }
  }

  ImGui::SameLine();
  if (ImGui::SmallButton("Remove")) {
    Material after = material;
    after.properties.erase(name);
    MOLE_TRY(push_edit(material, std::move(after)));
  }

  return mole::ok();
}

Result<void> MaterialPropertiesPanel::render_texture(const Material& material, const std::string& name, const AssetHandle<ImageAsset>& texture) {
  const UUID uuid = texture.get_uuid();
  const std::string label = uuid.is_nil() ? std::string("(none)") : project_assets->get_tree().label_of(uuid);

  ImGui::Button(label.c_str());
  std::optional<UUID> dropped;
  if (ImGuiDragDropTargetScope drop_target{}) {
    dropped = accept_asset_drop(EAssetType::Image);
  }
  ImGui::SameLine();
  ImGui::TextUnformatted(name.c_str());

  std::optional<AssetHandle<ImageAsset>> picked;
  if (dropped && *dropped != uuid) {
    MOLE_TRY_ASSIGN(picked, asset_manager->acquire<ImageAsset>(*dropped), "image {}", dropped->to_string());
  }
  if (!texture.is_null()) {
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear")) picked = AssetHandle<ImageAsset>{};
  }
  if (!picked) return mole::ok();

  Material after = material;
  after.properties.insert_or_assign(name, std::move(*picked));
  MOLE_TRY(push_edit(material, std::move(after)));
  return mole::ok();
}

Result<void> MaterialPropertiesPanel::render_add_property(const Material& material, const MaterialShaderLayout* layout) {
  ImGui::SeparatorText("Add property");

  ImGui::InputText("Name", new_property_name.data(), new_property_name.size());
  if (ImGuiComboScope combo{"Type", property_type_name(new_property_type)}) {
    for (EMaterialPropertyType type : ALL_PROPERTY_TYPES) {
      if (ImGui::Selectable(property_type_name(type), type == new_property_type)) new_property_type = type;
    }
  }

  const std::string_view new_name(new_property_name.data());
  const bool can_add = !new_name.empty() && !material.properties.contains(new_name);
  bool add_clicked = false;
  {
    ImGuiDisabledScope disabled{!can_add};
    add_clicked = ImGui::Button("Add");
  }
  if (add_clicked) {
    MOLE_TRY(add_property(material, std::string(new_name), new_property_type));
    new_property_name.fill('\0');
  }

  if (!layout) return mole::ok();

  std::vector<std::string> missing;
  for (const auto& [slot_name, slot] : layout->properties) {
    if (!material.properties.contains(slot_name)) missing.push_back(slot_name);
  }
  if (missing.empty()) return mole::ok();
  std::sort(missing.begin(), missing.end());

  ImGui::SeparatorText("In the shader, missing here");
  for (const std::string& slot_name : missing) {
    ImGuiIdScope id_scope{slot_name.c_str()};
    const EMaterialPropertyType type = type_for_slot_size(layout->properties.find(slot_name)->second.size);

    ImGui::TextUnformatted(slot_name.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("(%s)", property_type_name(type));
    ImGui::SameLine();
    if (ImGui::SmallButton("Add")) {
      MOLE_TRY(add_property(material, slot_name, type));
    }
  }

  return mole::ok();
}

Result<void> MaterialPropertiesPanel::add_property(const Material& material, std::string name, EMaterialPropertyType type) {
  Material after = material;
  after.properties.emplace(std::move(name), zero_property(type));
  MOLE_TRY(push_edit(material, std::move(after)));
  return mole::ok();
}

Result<void> MaterialPropertiesPanel::push_edit(Material before, Material after) {
  MOLE_TRY(command_history->push(std::make_unique<EditMaterialCommand>(material_pool, material_document->get_uuid(), std::move(before), std::move(after))), "material {}", material_document->get_relative_asset_path());
  return mole::ok();
}

Result<void> MaterialPropertiesPanel::commit_pending_edit() {
  // Waits for every item, not just the one that started the edit: the color picker popup edits through its own widgets
  if (!pending_before || ImGui::IsAnyItemActive()) return mole::ok();

  Material before = std::move(*pending_before);
  const bool changed = pending_changed;
  pending_before.reset();
  pending_changed = false;
  if (!changed) return mole::ok();

  MOLE_TRY_ASSIGN(const Material& current, material_pool->get(material_document->get_material_id()), "material {}", material_document->get_relative_asset_path());
  Material after = current;
  MOLE_TRY(push_edit(std::move(before), std::move(after)));
  return mole::ok();
}

} // mole
