#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class IFileSystem;
class AssetManager;

Result<std::vector<uint8_t>> read_asset_payload(IFileSystem* file_system, UUID uuid);

class IAssetPool {
public:
  virtual ~IAssetPool() = default;

  virtual void mark_missing(UUID uuid) = 0;
  virtual Result<void> reload(UUID uuid) = 0;
  virtual bool contains(UUID uuid) const = 0;
  virtual bool is_loaded(UUID uuid) const = 0;
  virtual uint32_t get_version(UUID uuid) const = 0;
};

template <typename T>
class AssetPool : public IAssetPool {
public:
  AssetPool(IFileSystem* file_system, AssetManager* asset_manager) :
    file_system(file_system),
    asset_manager(asset_manager) {}

  Result<AssetHandle<T>> load(UUID uuid) {
    // Check if the asset is already loaded
    auto it = cache.find(uuid);
    if (it != cache.end()) {
      uint32_t index = it->second;
      assets[index].ref_count++;
      return AssetHandle<T>(this, index, assets[index].generation);
    }

    MOLE_TRY_ASSIGN(T asset, load_asset_from_file(uuid));

    // I/O succeeded: only now take a slot, so a failed load leaves the pool untouched
    uint32_t index = allocate_slot(uuid);
    assets[index].asset = std::move(asset);
    assets[index].state = EAssetState::Loaded; // a reused slot is still Unloaded from release()

    return AssetHandle<T>(this, index, assets[index].generation);
  }

  /**
   * @brief Handle to uuid without reading anything from disk. An entry already in the pool gets another reference;
   * otherwise a new entry is registered as MissingOnDisk, which resolves to T::FALLBACK until reload(uuid) finds the
   * cooked asset. For callers that fall back after a failed load (AssetManager::acquire_or_fallback). The handle's
   * is_valid() is false while the entry is missing.
   */
  AssetHandle<T> acquire_missing(UUID uuid) {
    auto it = cache.find(uuid);
    if (it != cache.end()) {
      uint32_t index = it->second;
      assets[index].ref_count++;
      return AssetHandle<T>(this, index, assets[index].generation);
    }

    // The slot's asset is a default T{} (new, or reset by release()), and resolve() returns the fallback anyway
    uint32_t index = allocate_slot(uuid);
    assets[index].state = EAssetState::MissingOnDisk;
    return AssetHandle<T>(this, index, assets[index].generation);
  }

  Result<void> reload(UUID uuid) override {
    auto it = cache.find(uuid);
    if (it == cache.end()) {
      return mole::fail(std::format("asset {} not found in pool", uuid.to_string()));
    }

    uint32_t index = it->second;

    auto r_asset = load_asset_from_file(uuid);
    if (!r_asset) {
      assets[index].state = EAssetState::MissingOnDisk;
    }
    MOLE_TRY_ASSIGN(assets[index].asset, std::move(r_asset));
    assets[index].state = EAssetState::Loaded;
    assets[index].version++;
    return mole::ok();
  }

  Result<T> load_asset_from_file(UUID uuid) {
    auto r_read_bytes = read_asset_payload(file_system, uuid);
    if (!r_read_bytes && contains(uuid)) {
      mark_missing(uuid);
    }
    MOLE_TRY_ASSIGN(std::vector<uint8_t> bytes, std::move(r_read_bytes), "asset {}", uuid.to_string());

    std::string filepath = "assets://" + uuid.to_string() + ".asset";
    return parse_asset(filepath, std::move(bytes));
  }

  void mark_missing(UUID uuid) override {
    auto it = cache.find(uuid);
    if (it != cache.end()) {
      uint32_t index = it->second;
      assets[index].state = EAssetState::MissingOnDisk;
      assets[index].asset = T{};
      assets[index].version++;
    }
  }

  const T& resolve(uint32_t index, uint32_t generation) {
    if (index >= assets.size()) return fallback_asset;
    if (assets[index].generation != generation) return fallback_asset;
    if (assets[index].state == EAssetState::MissingOnDisk) return fallback_asset;
    return assets[index].asset;
  }

  void add_ref(uint32_t index, uint32_t generation) {
    if (index < assets.size() && assets[index].generation == generation) {
      assets[index].ref_count++;
    }
  }

  void release(uint32_t index, uint32_t generation) {
    if (index >= assets.size() || assets[index].generation != generation) return;

    assets[index].ref_count--;

    if (assets[index].ref_count == 0) {
      cache.erase(uuids[index]);
      assets[index].asset = T{};
      assets[index].version = 0;
      assets[index].generation++;
      assets[index].state = EAssetState::Unloaded;
      free_indices.push_back(index);
    }
  }

  bool contains(UUID uuid) const override { return cache.contains(uuid); }

  bool is_loaded(UUID uuid) const override {
    auto it = cache.find(uuid);
    if (it == cache.end()) return false;

    uint32_t index = it->second;
    return assets[index].state == EAssetState::Loaded;
  }

  bool is_loaded(uint32_t index, uint32_t generation) const {
    if (index >= assets.size()) return false;
    if (assets[index].generation != generation) return false;
    return assets[index].state == EAssetState::Loaded;
  }

  uint32_t get_version(UUID uuid) const override {
    auto it = cache.find(uuid);
    if (it == cache.end()) return 0;
    return assets[it->second].version;
  }

  UUID get_uuid(uint32_t index) const { return uuids[index]; }

  uint32_t get_version(uint32_t index) const { return assets[index].version; }

protected:
  Result<T> parse_asset(std::string_view filepath, std::vector<uint8_t> raw_bytes);

  IFileSystem* file_system;
  AssetManager* asset_manager;

private:
  enum class EAssetState {
    Loaded,
    MissingOnDisk,
    Unloaded,
  };

  struct AssetSlot {
    T asset;
    uint32_t generation = 1;
    uint32_t ref_count = 0;
    uint32_t version = 0;
    EAssetState state = EAssetState::Loaded;
  };

  /** @brief Takes a free slot (or appends one) for uuid with one reference and registers it in the cache. The caller sets the asset and state. */
  uint32_t allocate_slot(UUID uuid) {
    uint32_t index;
    if (!free_indices.empty()) {
      index = free_indices.back();
      free_indices.pop_back();
    } else {
      index = static_cast<uint32_t>(assets.size());
      assets.emplace_back();
      uuids.emplace_back();
    }

    uuids[index] = uuid;
    cache.try_emplace(uuids[index], index);
    assets[index].ref_count = 1;
    return index;
  }

  std::vector<AssetSlot> assets;
  T fallback_asset = T::FALLBACK;

  std::vector<UUID> uuids;
  std::vector<uint32_t> free_indices;
  std::unordered_map<UUID, uint32_t> cache;
};

template <typename T>
inline Result<T> AssetPool<T>::parse_asset(std::string_view filepath, std::vector<uint8_t> raw_bytes) {
  T asset;
  asset.data = std::move(raw_bytes);
  return asset;
}

template <>
Result<ImageAsset> AssetPool<ImageAsset>::parse_asset(std::string_view filepath, std::vector<uint8_t> raw_bytes);

template <>
Result<SceneAsset> AssetPool<SceneAsset>::parse_asset(std::string_view filepath, std::vector<uint8_t> raw_bytes);

template <>
Result<MaterialAsset> AssetPool<MaterialAsset>::parse_asset(std::string_view filepath, std::vector<uint8_t> raw_bytes);

} // mole
