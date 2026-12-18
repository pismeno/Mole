#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/material_types.hpp"
#include "utils/creflector.hpp"
#include "utils/result.hpp"
#include "utils/slot_map.hpp"
#include "utils/uuid.hpp"

namespace mole {

struct ResourcesContext;

class MaterialPool {
public:
  explicit MaterialPool(const ResourcesContext& context);
  ~MaterialPool() = default;

  /**
   * @brief Returns the material for `material_id`.
   * The reference stays valid until the next non-const call on the pool (an `add` may reallocate storage); don't store it.
   */
  Result<std::reference_wrapper<const Material>> get(MaterialID material_id) const;
  /** @brief Returns the material for `uuid`. Same lifetime rules as `get(MaterialID)`. */
  Result<std::reference_wrapper<const Material>> get(UUID uuid) const;

  Result<UUID> get_uuid(MaterialID material_id) const;

  Result<uint32_t> get_version(MaterialID material_id) const;
  Result<uint32_t> get_version(UUID uuid) const;

  [[nodiscard]] bool is_valid(MaterialID material_id) const noexcept;
  [[nodiscard]] bool is_valid(UUID uuid) const noexcept;

  Result<MaterialID> get_id(UUID uuid) const;

  MaterialID add(Material material);
  /**
   * @brief Adds a material linked to `asset`, or returns the existing one for its UUID. Fails only for a null handle:
   * a missing asset gives a material built from MaterialAsset::FALLBACK that reload_all_from_source fills in once the
   * asset is reloaded.
   */
  Result<MaterialID> add(const AssetHandle<MaterialAsset>& asset);

  Result<void> set_property(MaterialID material_id, std::string_view property, MaterialProperty value);
  Result<void> set_property(UUID uuid, std::string_view property, MaterialProperty value);
  Result<void> set_vertex_shader(MaterialID material_id, AssetHandle<VertexShaderAsset> shader);
  Result<void> set_vertex_shader(UUID uuid, AssetHandle<VertexShaderAsset> shader);
  Result<void> set_fragment_shader(MaterialID material_id, AssetHandle<FragmentShaderAsset> shader);
  Result<void> set_fragment_shader(UUID uuid, AssetHandle<FragmentShaderAsset> shader);

  /**
   * @brief Replaces the whole material (shaders and properties) and bumps its version. The UUID, source asset and
   * synced asset version are kept.
   */
  Result<void> replace(MaterialID material_id, Material material);

  Result<void> set_source_asset(MaterialID material_id, AssetHandle<MaterialAsset> asset);
  Result<AssetHandle<MaterialAsset>> get_source_asset(MaterialID material_id) const;

  Result<void> reload_from_source(MaterialID material_id);
  Result<void> reload_from_source(UUID uuid);
  void reload_all_from_source();

  /**
   * @brief Marks `material_id` as used in the current sweep round. Unknown or stale IDs (e.g. `MaterialID::INVALID` on
   * a drawable without a material) are ignored: there is nothing to keep alive.
   */
  void mark(MaterialID material_id);
  /** @brief Marks every ID in `material_ids`; duplicates are fine. Same rules as `mark(MaterialID)`. */
  void mark(std::span<const MaterialID> material_ids);
  /**
   * @brief Destroys every material that went unmarked for more than `max_missed_sweeps` sweeps, then starts the next
   * round. Every root (all scenes and other holders of a MaterialID) must be marked since the previous sweep, or its
   * materials count as unused. A new material counts as marked in the round it was added.
   */
  void sweep(uint32_t max_missed_sweeps);

  void clear();

  template <CReflector TReflector>
  requires(TReflector::is_writing())
  Result<void> save_material(TReflector& re, MaterialID material_id) const {
    MOLE_TRY_ASSIGN(const Material& mat, get(material_id));

    UUID vert_uuid = mat.vertex_shader ? mat.vertex_shader.get_uuid() : UUID{};
    UUID frag_uuid = mat.fragment_shader ? mat.fragment_shader.get_uuid() : UUID{};

    serialize(re, "vertex_shader", vert_uuid);
    serialize(re, "fragment_shader", frag_uuid);

    // Sorted by name so saved files are stable under version control
    using PropertyEntry = std::pair<const std::string, MaterialProperty>;
    std::vector<const PropertyEntry*> sorted_properties;
    sorted_properties.reserve(mat.properties.size());
    for (const PropertyEntry& property : mat.properties) {
      sorted_properties.push_back(&property);
    }
    std::sort(sorted_properties.begin(), sorted_properties.end(), [](const PropertyEntry* a, const PropertyEntry* b) { return a->first < b->first; });

    uint32_t prop_count = static_cast<uint32_t>(sorted_properties.size());
    re.begin_array("properties", prop_count);

    for (const PropertyEntry* property : sorted_properties) {
      const auto& [name, prop] = *property;
      re.begin_object(nullptr);
      std::string name_copy = name;
      serialize(re, "name", name_copy);

      std::visit([&](const auto& val) {
        using T = std::decay_t<decltype(val)>;
        if constexpr (std::is_same_v<T, float>) {
          EMaterialPropertyType type = EMaterialPropertyType::Float;
          serialize(re, "type", type);
          float f = val;
          serialize(re, "value", f);
        } else if constexpr (std::is_same_v<T, int>) {
          EMaterialPropertyType type = EMaterialPropertyType::Int;
          serialize(re, "type", type);
          int32_t i = static_cast<int32_t>(val);
          serialize(re, "value", i);
        } else if constexpr (std::is_same_v<T, glm::vec2>) {
          EMaterialPropertyType type = EMaterialPropertyType::Vec2;
          serialize(re, "type", type);
          glm::vec2 v = val;
          serialize(re, "value", v);
        } else if constexpr (std::is_same_v<T, glm::vec3>) {
          EMaterialPropertyType type = EMaterialPropertyType::Vec3;
          serialize(re, "type", type);
          glm::vec3 v = val;
          serialize(re, "value", v);
        } else if constexpr (std::is_same_v<T, glm::vec4>) {
          EMaterialPropertyType type = EMaterialPropertyType::Vec4;
          serialize(re, "type", type);
          glm::vec4 v = val;
          serialize(re, "value", v);
        } else if constexpr (std::is_same_v<T, AssetHandle<ImageAsset>>) {
          EMaterialPropertyType type = EMaterialPropertyType::Texture;
          serialize(re, "type", type);
          UUID tex_uuid = val ? val.get_uuid() : UUID{};
          serialize(re, "value", tex_uuid);
        }
      }, prop);

      re.end_object();
    }

    re.end_array();
    return mole::ok();
  }

  template <CReflector TReflector>
  requires(!TReflector::is_writing())
  Result<MaterialID> load_material(TReflector& re, UUID material_uuid = {}) {

    UUID vert_uuid{};
    UUID frag_uuid{};
    serialize(re, "vertex_shader", vert_uuid);
    serialize(re, "fragment_shader", frag_uuid);

    Material mat;
    if (!vert_uuid.is_nil()) {
      MOLE_TRY_ASSIGN(mat.vertex_shader, asset_manager->acquire<VertexShaderAsset>(vert_uuid), "material {}: vertex shader {}", material_uuid.to_string(), vert_uuid.to_string());
    }

    if (!frag_uuid.is_nil()) {
      MOLE_TRY_ASSIGN(mat.fragment_shader, asset_manager->acquire<FragmentShaderAsset>(frag_uuid), "material {}: fragment shader {}", material_uuid.to_string(), frag_uuid.to_string());
    }

    uint32_t prop_count = 0;
    re.begin_array("properties", prop_count);

    for (uint32_t i = 0; i < prop_count; ++i) {
      re.begin_object(nullptr);
      std::string name;
      serialize(re, "name", name);
      EMaterialPropertyType type = EMaterialPropertyType::Float;
      serialize(re, "type", type);

      switch (type) {
        case EMaterialPropertyType::Float: {
          float f = 0.0f;
          serialize(re, "value", f);
          mat.properties.emplace(name, f);
          break;
        }
        case EMaterialPropertyType::Int: {
          int32_t val = 0;
          serialize(re, "value", val);
          mat.properties.emplace(name, static_cast<int>(val));
          break;
        }
        case EMaterialPropertyType::Vec2: {
          glm::vec2 v{0.0f};
          serialize(re, "value", v);
          mat.properties.emplace(name, v);
          break;
        }
        case EMaterialPropertyType::Vec3: {
          glm::vec3 v{0.0f};
          serialize(re, "value", v);
          mat.properties.emplace(name, v);
          break;
        }
        case EMaterialPropertyType::Vec4: {
          glm::vec4 v{0.0f};
          serialize(re, "value", v);
          mat.properties.emplace(name, v);
          break;
        }
        case EMaterialPropertyType::Texture: {
          UUID tex_uuid{};
          serialize(re, "value", tex_uuid);
          AssetHandle<ImageAsset> tex_handle;
          if (!tex_uuid.is_nil()) {
            tex_handle = asset_manager->acquire_or_fallback<ImageAsset>(tex_uuid);
          }
          mat.properties.emplace(name, std::move(tex_handle));
          break;
        }
      }

      re.end_object();
    }

    re.end_array();

    MaterialID id = add(std::move(mat));
    if (!material_uuid.is_nil()) {
      entries.get(id)->uuid = material_uuid;
      uuid_to_id[material_uuid] = id;
    }
    return id;
  }

private:
  struct MaterialEntry {
    Material material{};
    uint32_t version{0};
    uint32_t last_marked_sweep{0};
    UUID uuid{};
    AssetHandle<MaterialAsset> source_asset{};
    uint32_t synced_asset_version{0};
  };

  std::unordered_map<UUID, MaterialID> uuid_to_id;
  SlotMap<MaterialID, MaterialEntry> entries;
  uint32_t current_sweep = 0;

  AssetManager* asset_manager;
};

} // mole
