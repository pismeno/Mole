#pragma once

#include <concepts>
#include <cstdint>
#include <format>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "resources/asset_handle.hpp"
#include "resources/asset_pool.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Failure;
class IFileSystem;
class Logger;
struct ResourcesContext;

/**
 * @brief Central manager for loading, caching, and retrieving assets via type-specific pools.
 */
class AssetManager {
  template <typename T>
  friend class AssetHandle;

public:
  template <std::derived_from<Asset> T>
  Result<AssetHandle<T>> acquire(UUID uuid) {
    auto* pool = get_pool<T>();

    if (pool->contains(uuid)) {
      MOLE_TRY_ASSIGN(AssetHandle<T> handle, pool->load(uuid), "asset {}", uuid.to_string());
      return handle;
    }

    for (const auto& [type, other_pool] : asset_pools) {
      if (type != T::ASSET_TYPE && other_pool->contains(uuid)) {
        return mole::fail(std::format("asset {}: requested type {} does not match type {} of the active pool", uuid.to_string(), static_cast<int>(T::ASSET_TYPE), static_cast<int>(type)));
      }
    }

    MOLE_TRY_ASSIGN(AssetHeader header, read_asset_header("assets://" + uuid.to_string() + ".asset"), "asset {}", uuid.to_string());

    if (header.asset_type != T::ASSET_TYPE) {
      return mole::fail(std::format("asset {}: requested type {} does not match type {} in the asset header", uuid.to_string(), static_cast<int>(T::ASSET_TYPE), static_cast<int>(header.asset_type)));
    }

    MOLE_TRY_ASSIGN(AssetHandle<T> handle, pool->load(uuid), "asset {}", uuid.to_string());
    return handle;
  }

  template <std::derived_from<Asset> T>
  AssetHandle<T> acquire_or_fallback(UUID uuid) {
    auto r_acquire = acquire<T>(uuid);
    if (!r_acquire) {
      log_fallback(r_acquire.failure(), uuid, T::ASSET_TYPE);
      return get_pool<T>()->acquire_missing(uuid);
    }
    return std::move(r_acquire).value();
  }

  void unload(UUID uuid);
  void unload(UUID uuid, EAssetType type);
  template <std::derived_from<Asset> T>
  void unload(UUID uuid) {
    unload(uuid, T::ASSET_TYPE);
  }

  Result<void> reload(UUID uuid);
  Result<void> reload(UUID uuid, EAssetType type);
  template <std::derived_from<Asset> T>
  Result<void> reload(UUID uuid) {
    return reload(uuid, T::ASSET_TYPE);
  }

  /** @brief Whether the pool of that type holds the asset, loaded or marked missing (so reload can refresh it). */
  [[nodiscard]] bool contains(UUID uuid, EAssetType type) const;

  uint32_t get_version(UUID uuid);
  uint32_t get_version(UUID uuid, EAssetType type);
  template <std::derived_from<Asset> T>
  uint32_t get_version(UUID uuid) {
    return get_version(uuid, T::ASSET_TYPE);
  }

  /**
   * @return Result containing a unique pointer to the created manager, or an error.
   */
  static Result<std::unique_ptr<AssetManager>> create(const ResourcesContext& context);

private:
  explicit AssetManager(const ResourcesContext& context);

  /**
   * @return Pointer to the type-specific AssetPool, creating it if it does not yet exist.
   */
  template <typename T>
  AssetPool<T>* get_pool() {
    auto it = asset_pools.find(T::ASSET_TYPE);

    if (it == asset_pools.end()) {
      it = asset_pools.emplace(T::ASSET_TYPE, std::make_unique<AssetPool<T>>(file_system, this)).first;
    }

    return static_cast<AssetPool<T>*>(it->second.get());
  }

  Result<AssetHeader> read_asset_header(std::string_view virtual_path);
  void log_fallback(const Failure& failure, UUID uuid, EAssetType type) const;

  std::unordered_map<EAssetType, std::unique_ptr<IAssetPool>> asset_pools;

  IFileSystem* file_system;
  Logger* logger;
};

} // mole
