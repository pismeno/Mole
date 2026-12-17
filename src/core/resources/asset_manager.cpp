#include "resources/asset_manager.hpp"

#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"

namespace mole {

AssetManager::AssetManager(const ResourcesContext& context) :
  file_system(context.os_context->file_system),
  logger(context.os_context->logger) {}

void AssetManager::log_fallback(const Failure& failure, UUID uuid, EAssetType type) const {
  logger->warn(failure, "Failed to acquire asset {} (type {}), using its fallback until it can be reloaded", uuid.to_string(), static_cast<int>(type));
}

Result<std::unique_ptr<AssetManager>> AssetManager::create(const ResourcesContext& context) {
  return std::unique_ptr<AssetManager>(new AssetManager(context));
}

void AssetManager::unload(UUID uuid) {
  for (auto& [type, pool] : asset_pools) {
    if (pool->contains(uuid)) {
      pool->mark_missing(uuid);
      return;
    }
  }
}

void AssetManager::unload(UUID uuid, EAssetType type) {
  auto it = asset_pools.find(type);
  if (it != asset_pools.end()) {
    it->second->mark_missing(uuid);
  }
}

Result<void> AssetManager::reload(UUID uuid) {
  for (auto& [type, pool] : asset_pools) {
    if (pool->contains(uuid)) {
      MOLE_TRY(pool->reload(uuid), "asset {}", uuid.to_string());
      return mole::ok();
    }
  }
  return mole::fail(std::format("asset {} is not loaded in any active pool", uuid.to_string()));
}

Result<void> AssetManager::reload(UUID uuid, EAssetType type) {
  auto it = asset_pools.find(type);
  if (it == asset_pools.end()) {
    return mole::fail(std::format("asset {}: no pool found for asset type {}", uuid.to_string(), static_cast<int>(type)));
  }
  MOLE_TRY(it->second->reload(uuid), "asset {}", uuid.to_string());
  return mole::ok();
}

bool AssetManager::contains(UUID uuid, EAssetType type) const {
  auto it = asset_pools.find(type);
  return it != asset_pools.end() && it->second->contains(uuid);
}

uint32_t AssetManager::get_version(UUID uuid) {
  for (auto& [type, pool] : asset_pools) {
    if (pool->contains(uuid)) {
      return pool->get_version(uuid);
    }
  }
  return 0;
}

uint32_t AssetManager::get_version(UUID uuid, EAssetType type) {
  auto it = asset_pools.find(type);
  if (it != asset_pools.end()) {
    return it->second->get_version(uuid);
  }
  return 0;
}

Result<AssetHeader> AssetManager::read_asset_header(const std::string_view virtual_path) {
  MOLE_TRY_ASSIGN(std::vector<uint8_t> bytes, file_system->read_chunk(virtual_path, 0, sizeof(AssetHeader)), "asset header");

  if (bytes.size() < sizeof(AssetHeader)) {
    return mole::fail(std::format("failed to read asset header, file might be too small: {}", virtual_path));
  }

  AssetHeader header{};
  std::memcpy(&header, bytes.data(), sizeof(AssetHeader));

  if (std::string_view(header.magic, 4) != ASSET_MAGIC) {
    return mole::fail(std::format("invalid asset magic number: {}", virtual_path));
  }

  if (header.version != ASSET_CURRENT_VERSION) {
    return mole::fail(std::format("unsupported asset version {}: {}", header.version, virtual_path));
  }

  return header;
}

} // mole
