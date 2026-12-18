#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "resources/asset_types.hpp"
#include "utils/creflector.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

namespace mole {

/** @brief ImGui drag-drop payload type id for dragging an asset (payload data is AssetDragPayload). */
constexpr const char* ASSET_DRAG_PAYLOAD_TYPE = "MOLE_ASSET";

/** @brief Drag-drop payload of an asset, accepted by AssetRef fields of the matching type. */
struct AssetDragPayload {
  UUID uuid{};
  EAssetType type = EAssetType::Unkown;
};

/**
 * @brief Accepts an asset dragged onto the last item if it has the given type, and returns its UUID once dropped.
 * Call inside an open ImGuiDragDropTargetScope. Assets of other types are not accepted (no drop highlight).
 */
[[nodiscard]] std::optional<UUID> accept_asset_drop(EAssetType type);

/** @brief What asset_ref_input reports about its UUID input. */
struct AssetRefInputState {
  /** @brief ref.uuid changed, by typing a complete UUID or by a drop. */
  bool changed = false;
  /** @brief The text input is being edited. */
  bool active = false;
  /** @brief The text input was just released after an edit. */
  bool committed = false;
};

/**
 * @brief The editor's asset reference field: a UUID text input that also accepts an asset of ref.type dragged onto it
 * (e.g. from the asset browser), followed by the asset type. Edits ref.uuid in place.
 */
[[nodiscard]] AssetRefInputState asset_ref_input(const char* label, AssetRef& ref);

/**
 * @brief Writing reflector that shows every reflected value as an ImGui widget.
 *
 * It never modifies the reflected data. Every (possibly edited) value is written into the output JSON in the
 * same layout as JsonWriteReflector, so the edits can be applied with JsonReadReflector.
 */
class ImGuiReflector {
public:
  explicit ImGuiReflector(nlohmann::json& output);

  static constexpr bool is_writing() noexcept { return true; }

  void field(const char* name, int32_t& value);
  void field(const char* name, uint32_t& value);
  void field(const char* name, uint64_t& value);
  void field(const char* name, float& value);
  void field(const char* name, bool& value);
  void field(const char* name, std::string& value);
  void field(const char* name, glm::vec2& value);
  void field(const char* name, glm::vec3& value);
  void field(const char* name, glm::vec4& value);
  void field(const char* name, UUID& value);
  void field(const char* name, AssetRef& value);

  void begin_object(const char* name);
  void end_object();
  void begin_array(const char* name, uint32_t& count);
  void end_array();

  /** @brief Whether any widget changed its value this frame. */
  [[nodiscard]] bool is_changed() const noexcept;
  /** @brief Whether any widget is being interacted with (e.g. dragged or typed into). */
  [[nodiscard]] bool is_editing_active() const noexcept;
  /** @brief Whether an edit was finished this frame (widget deactivated after a change). */
  [[nodiscard]] bool is_edit_committed() const noexcept;

private:
  struct Scope {
    bool is_array = false;
    bool tree_pushed = false;
    bool hides = false;
    uint32_t next_index = 0;
  };

  [[nodiscard]] bool widgets_visible() const noexcept;
  [[nodiscard]] std::string make_label(const char* name);
  void begin_scope(const char* name, bool is_array);
  void end_scope();
  void track_item(bool item_changed);

  JsonWriteReflector json_writer;
  std::vector<Scope> scope_stack;
  uint32_t hidden_depth = 0;

  bool changed = false;
  bool editing_active = false;
  bool edit_committed = false;
};

static_assert(CReflector<ImGuiReflector>);

} // mole
