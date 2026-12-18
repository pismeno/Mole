#include "resources/material_pool.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/material_types.hpp"
#include "resources/resources_context.hpp"

namespace mole {

MaterialPool::MaterialPool(const ResourcesContext& context) :
  asset_manager(context.asset_manager) {}

bool MaterialPool::is_valid(MaterialID material_id) const noexcept { return entries.contains(material_id); }

bool MaterialPool::is_valid(UUID uuid) const noexcept {
  if (uuid.is_nil()) {
    return false;
  }
  auto it = uuid_to_id.find(uuid);
  if (it != uuid_to_id.end()) {
    return is_valid(it->second);
  }
  return false;
}

Result<MaterialID> MaterialPool::get_id(UUID uuid) const {
  if (uuid.is_nil()) {
    return mole::fail("UUID is nil");
  }
  auto it = uuid_to_id.find(uuid);
  if (it != uuid_to_id.end() && is_valid(it->second)) {
    return it->second;
  }
  return mole::fail("Material not found for UUID");
}

MaterialID MaterialPool::add(Material material) {
  MaterialEntry entry{
    .material = std::move(material),
    .version = 1,
    .last_marked_sweep = current_sweep
  };
  return entries.insert(std::move(entry));
}

Result<MaterialID> MaterialPool::add(const AssetHandle<MaterialAsset>& asset) {
  // A missing asset is accepted: it resolves to MaterialAsset::FALLBACK, and reload_all_from_source syncs the real
  // data once a reload brings the asset back.
  if (asset.is_null()) {
    return mole::fail("Null MaterialAsset handle");
  }

  UUID uuid = asset.get_uuid();
  if (!uuid.is_nil()) {
    auto it = uuid_to_id.find(uuid);
    if (it != uuid_to_id.end() && is_valid(it->second)) {
      mark(it->second);
      return it->second;
    }
  }

  Material mat;
  mat.vertex_shader = asset->vertex_shader;
  mat.fragment_shader = asset->fragment_shader;
  mat.properties = asset->properties;

  MaterialID id = add(std::move(mat));
  MaterialEntry& entry = *entries.get(id);
  entry.uuid = uuid;
  entry.source_asset = asset;
  entry.synced_asset_version = asset.get_version();

  if (!uuid.is_nil()) {
    uuid_to_id[uuid] = id;
  }

  return id;
}

Result<std::reference_wrapper<const Material>> MaterialPool::get(MaterialID material_id) const {
  const MaterialEntry* entry = entries.get(material_id);
  if (!entry) {
    return mole::fail("MaterialID is invalid");
  }
  return std::cref(entry->material);
}

Result<std::reference_wrapper<const Material>> MaterialPool::get(UUID uuid) const {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY_ASSIGN(const Material& material, get(material_id), "material {}", uuid.to_string());
  return std::cref(material);
}

Result<UUID> MaterialPool::get_uuid(MaterialID material_id) const {
  const MaterialEntry* entry = entries.get(material_id);
  if (!entry) {
    return mole::fail("MaterialID is invalid");
  }
  return entry->uuid;
}

Result<uint32_t> MaterialPool::get_version(MaterialID material_id) const {
  const MaterialEntry* entry = entries.get(material_id);
  if (!entry) {
    return mole::fail("MaterialID is invalid");
  }
  return entry->version;
}

Result<uint32_t> MaterialPool::get_version(UUID uuid) const {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY_ASSIGN(uint32_t version, get_version(material_id), "material {}", uuid.to_string());
  return version;
}

Result<void> MaterialPool::set_property(MaterialID material_id, std::string_view property, MaterialProperty value) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;
  auto& props = entry.material.properties;
  if (auto it = props.find(property); it != props.end()) {
    it->second = std::move(value);
  } else {
    props.emplace(std::string(property), std::move(value));
  }
  entry.version++;
  return mole::ok();
}

Result<void> MaterialPool::set_property(UUID uuid, std::string_view property, MaterialProperty value) {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY(set_property(material_id, property, std::move(value)), "material {}", uuid.to_string());
  return mole::ok();
}

Result<void> MaterialPool::set_vertex_shader(MaterialID material_id, AssetHandle<VertexShaderAsset> shader) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;
  entry.material.vertex_shader = std::move(shader);
  entry.version++;
  return mole::ok();
}

Result<void> MaterialPool::set_vertex_shader(UUID uuid, AssetHandle<VertexShaderAsset> shader) {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY(set_vertex_shader(material_id, std::move(shader)), "material {}", uuid.to_string());
  return mole::ok();
}

Result<void> MaterialPool::set_fragment_shader(MaterialID material_id, AssetHandle<FragmentShaderAsset> shader) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;
  entry.material.fragment_shader = std::move(shader);
  entry.version++;
  return mole::ok();
}

Result<void> MaterialPool::set_fragment_shader(UUID uuid, AssetHandle<FragmentShaderAsset> shader) {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY(set_fragment_shader(material_id, std::move(shader)), "material {}", uuid.to_string());
  return mole::ok();
}

Result<void> MaterialPool::replace(MaterialID material_id, Material material) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;
  entry.material = std::move(material);
  entry.version++;
  return mole::ok();
}

Result<void> MaterialPool::set_source_asset(MaterialID material_id, AssetHandle<MaterialAsset> asset) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;

  if (!asset.is_valid()) {
    if (!entry.uuid.is_nil()) {
      uuid_to_id.erase(entry.uuid);
      entry.uuid = UUID{};
    }
    entry.source_asset = AssetHandle<MaterialAsset>{};
    entry.synced_asset_version = 0;
    return mole::ok();
  }

  UUID uuid = asset.get_uuid();
  if (uuid.is_nil()) {
    return mole::fail("Source asset has nil UUID");
  }

  auto it = uuid_to_id.find(uuid);
  if (it != uuid_to_id.end() && it->second != material_id && is_valid(it->second)) {
    return mole::fail("UUID already mapped to another valid MaterialID");
  }

  if (!entry.uuid.is_nil() && entry.uuid != uuid) {
    uuid_to_id.erase(entry.uuid);
  }

  uuid_to_id[uuid] = material_id;
  entry.uuid = uuid;
  entry.source_asset = asset;
  entry.synced_asset_version = asset.get_version();

  entry.material.vertex_shader = asset->vertex_shader;
  entry.material.fragment_shader = asset->fragment_shader;
  entry.material.properties = asset->properties;
  entry.version++;

  return mole::ok();
}

Result<AssetHandle<MaterialAsset>> MaterialPool::get_source_asset(MaterialID material_id) const {
  const MaterialEntry* entry = entries.get(material_id);
  if (!entry) {
    return mole::fail("MaterialID is invalid");
  }
  return entry->source_asset;
}

Result<void> MaterialPool::reload_from_source(MaterialID material_id) {
  MaterialEntry* found_entry = entries.get(material_id);
  if (!found_entry) {
    return mole::fail("MaterialID is invalid");
  }
  MaterialEntry& entry = *found_entry;
  if (!entry.source_asset.is_valid()) {
    return mole::fail("Material does not have a source asset");
  }

  const auto& asset = entry.source_asset;
  entry.material.vertex_shader = asset->vertex_shader;
  entry.material.fragment_shader = asset->fragment_shader;
  entry.material.properties = asset->properties;
  entry.synced_asset_version = asset.get_version();
  entry.version++;

  return mole::ok();
}

Result<void> MaterialPool::reload_from_source(UUID uuid) {
  MOLE_TRY_ASSIGN(MaterialID material_id, get_id(uuid), "material {}", uuid.to_string());
  MOLE_TRY(reload_from_source(material_id), "material {}", uuid.to_string());
  return mole::ok();
}

void MaterialPool::reload_all_from_source() {
  entries.for_each([](MaterialID, MaterialEntry& entry) {
    if (entry.source_asset.is_valid() && entry.source_asset.get_version() != entry.synced_asset_version) {
      const auto& asset = entry.source_asset;
      entry.material.vertex_shader = asset->vertex_shader;
      entry.material.fragment_shader = asset->fragment_shader;
      entry.material.properties = asset->properties;
      entry.synced_asset_version = asset.get_version();
      entry.version++;
    }
  });
}

void MaterialPool::mark(MaterialID material_id) {
  MaterialEntry* entry = entries.get(material_id);
  // Documented normal path: an unknown or stale ID (no material assigned, or already swept) has nothing to keep alive
  if (!entry) return;
  entry->last_marked_sweep = current_sweep;
}

void MaterialPool::mark(std::span<const MaterialID> material_ids) {
  for (MaterialID material_id : material_ids) {
    mark(material_id);
  }
}

void MaterialPool::sweep(uint32_t max_missed_sweeps) {
  std::vector<MaterialID> unused;
  entries.for_each([this, max_missed_sweeps, &unused](MaterialID material_id, const MaterialEntry& entry) {
    if (current_sweep - entry.last_marked_sweep <= max_missed_sweeps) return;
    unused.push_back(material_id);
    auto it = uuid_to_id.find(entry.uuid);
    if (it != uuid_to_id.end() && it->second == material_id) {
      uuid_to_id.erase(it);
    }
  });

  for (MaterialID material_id : unused) {
    entries.erase(material_id);
  }

  current_sweep++;
}

void MaterialPool::clear() {
  entries.clear();
  uuid_to_id.clear();
}

} // mole
