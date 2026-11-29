#include "editor/im_gui_reflector.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>

#include <glm/glm.hpp>
#include <imgui.h>
#include <nlohmann/json.hpp>

#include "resources/asset_types.hpp"
#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

namespace mole {

namespace {

constexpr float DRAG_SPEED = 0.1f;
constexpr size_t TEXT_BUFFER_SIZE = 256;

const char* asset_type_name(EAssetType type) {
  switch (type) {
    case EAssetType::Text: return "Text";
    case EAssetType::GenericBinary: return "Binary";
    case EAssetType::VertexShader: return "Vertex Shader";
    case EAssetType::FragmentShader: return "Fragment Shader";
    case EAssetType::ComputeShader: return "Compute Shader";
    case EAssetType::GeometryShader: return "Geometry Shader";
    case EAssetType::TessControlShader: return "Tess Control Shader";
    case EAssetType::TessEvaluationShader: return "Tess Evaluation Shader";
    case EAssetType::Image: return "Image";
    case EAssetType::Scene: return "Scene";
    case EAssetType::Material: return "Material";
    case EAssetType::Unkown: break;
  }
  return "Asset";
}

} // anonymous

ImGuiReflector::ImGuiReflector(nlohmann::json& output) :
  json_writer(output) {}

std::string ImGuiReflector::make_label(const char* name) {
  if (name) return name;
  if (!scope_stack.empty() && scope_stack.back().is_array) {
    return "[" + std::to_string(scope_stack.back().next_index++) + "]";
  }
  return "##unnamed";
}

void ImGuiReflector::track_item(bool item_changed) {
  changed |= item_changed;
  editing_active |= ImGui::IsItemActive();
  edit_committed |= ImGui::IsItemDeactivatedAfterEdit();
}

void ImGuiReflector::field(const char* name, int32_t& value) {
  int32_t temp = value;
  if (widgets_visible()) track_item(ImGui::DragInt(make_label(name).c_str(), &temp));
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, uint32_t& value) {
  uint32_t temp = value;
  if (widgets_visible()) track_item(ImGui::DragScalar(make_label(name).c_str(), ImGuiDataType_U32, &temp));
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, uint64_t& value) {
  uint64_t temp = value;
  if (widgets_visible()) track_item(ImGui::DragScalar(make_label(name).c_str(), ImGuiDataType_U64, &temp));
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, float& value) {
  float temp = value;
  if (widgets_visible()) track_item(ImGui::DragFloat(make_label(name).c_str(), &temp, DRAG_SPEED));
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, bool& value) {
  bool temp = value;
  if (widgets_visible()) track_item(ImGui::Checkbox(make_label(name).c_str(), &temp));
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, std::string& value) {
  std::string temp = value;
  if (widgets_visible()) {
    std::array<char, TEXT_BUFFER_SIZE> buffer{};
    std::strncpy(buffer.data(), temp.c_str(), buffer.size() - 1);
    bool item_changed = ImGui::InputText(make_label(name).c_str(), buffer.data(), buffer.size());
    track_item(item_changed);
    if (item_changed) temp = buffer.data();
  }
  json_writer.field(name, temp);
}

void ImGuiReflector::field(const char* name, glm::vec2& value) {
  glm::vec2 temp = value;
  if (widgets_visible()) track_item(ImGui::DragFloat2(make_label(name).c_str(), &temp.x, DRAG_SPEED));
  serialize_field(json_writer, name, temp);
}

void ImGuiReflector::field(const char* name, glm::vec3& value) {
  glm::vec3 temp = value;
  if (widgets_visible()) track_item(ImGui::DragFloat3(make_label(name).c_str(), &temp.x, DRAG_SPEED));
  serialize_field(json_writer, name, temp);
}

void ImGuiReflector::field(const char* name, glm::vec4& value) {
  glm::vec4 temp = value;
  if (widgets_visible()) track_item(ImGui::DragFloat4(make_label(name).c_str(), &temp.x, DRAG_SPEED));
  serialize_field(json_writer, name, temp);
}

bool ImGuiReflector::uuid_input(const char* label, UUID& value) {
  std::array<char, TEXT_BUFFER_SIZE> buffer{};
  std::string text = value.is_nil() ? std::string{} : value.to_string();
  std::strncpy(buffer.data(), text.c_str(), buffer.size() - 1);
  if (!ImGui::InputText(label, buffer.data(), buffer.size())) return false;

  // Only accept a complete UUID (or an empty string for nil), partial input keeps the old value
  UUID parsed = UUID::from_string(buffer.data());
  if (parsed.is_nil() && buffer[0] != '\0') return false;
  value = parsed;
  return true;
}

void ImGuiReflector::field(const char* name, UUID& value) {
  UUID temp = value;
  if (widgets_visible()) track_item(uuid_input(make_label(name).c_str(), temp));
  serialize_field(json_writer, name, temp);
}

void ImGuiReflector::field(const char* name, AssetRef& value) {
  AssetRef temp = value;
  if (widgets_visible()) {
    track_item(uuid_input(make_label(name).c_str(), temp.uuid));

    // Accept assets dragged onto the field (e.g. from the asset browser), but only of the matching type
    if (ImGui::BeginDragDropTarget()) {
      const ImGuiPayload* pending = ImGui::GetDragDropPayload();
      if (pending && pending->IsDataType(ASSET_DRAG_PAYLOAD_TYPE) && pending->DataSize == sizeof(AssetDragPayload)) {
        AssetDragPayload dragged;
        std::memcpy(&dragged, pending->Data, sizeof(AssetDragPayload));
        if (dragged.type == temp.type && ImGui::AcceptDragDropPayload(ASSET_DRAG_PAYLOAD_TYPE)) {
          temp.uuid = dragged.uuid;
          track_item(true);
        }
      }
      ImGui::EndDragDropTarget();
    }

    ImGui::SameLine();
    ImGui::TextDisabled("%s", asset_type_name(temp.type));
  }
  serialize_field(json_writer, name, temp);
}

void ImGuiReflector::begin_scope(const char* name, bool is_array) {
  Scope scope{
    .is_array = is_array
  };
  std::string label = make_label(name); // always called, so array element numbering stays consistent
  if (widgets_visible()) {
    if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
      scope.tree_pushed = true;
    } else {
      scope.hides = true;
      ++hidden_depth;
    }
  }
  scope_stack.push_back(scope);
}

void ImGuiReflector::end_scope() {
  Scope scope = scope_stack.back();
  scope_stack.pop_back();
  if (scope.tree_pushed) ImGui::TreePop();
  if (scope.hides) --hidden_depth;
}

void ImGuiReflector::begin_object(const char* name) {
  begin_scope(name, false);
  json_writer.begin_object(name);
}

void ImGuiReflector::end_object() {
  json_writer.end_object();
  end_scope();
}

void ImGuiReflector::begin_array(const char* name, uint32_t& count) {
  begin_scope(name, true);
  json_writer.begin_array(name, count);
}

void ImGuiReflector::end_array() {
  json_writer.end_array();
  end_scope();
}

} // mole
