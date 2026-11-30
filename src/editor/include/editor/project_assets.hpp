#pragma once

#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "resources/asset_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

struct EditorContext;
class AssetManager;
class IFileSystem;

struct AssetInfo{
  std::string file_name;
  AssetRef asset;
};

class ProjectAssets {
public:
  explicit ProjectAssets(const EditorContext& context);
  ~ProjectAssets() = default;

  template <std::derived_from<Asset> T>
  Result<UUID> resolve(std::string_view path) const {
    return resolve(path, T::ASSET_TYPE);
  }
  Result<UUID> resolve(std::string_view path, EAssetType asset_type) const;
  Result<std::vector<UUID>> get_cooked_uuids(std::string_view path, EAssetType asset_type) const;
  /**
   * @brief Lists cooked assets under a path relative to `project://assets/`.
   *
   * For an asset file, returns every asset cooked from it. For a directory, recursively returns the cooked assets of
   * every asset file inside it, skipping files without a valid .meta file (e.g. still pending meta generation).
   */
  Result<std::vector<AssetInfo>> get_cooked_assets(std::string_view path) const;
  Result<std::vector<UUID>> get_all_cooked_uuids(EAssetType asset_type) const;
  Result<std::vector<AssetInfo>> get_all_cooked_assets() const;
  Result<void> remove(std::string_view path) const;
  Result<void> make_file(std::string_view path) const;
  /** @brief Bumps the revision; call whenever files under project://assets/ may have changed. */
  void mark_dirty();
  /** @brief Incremented on every change to project://assets/, lets panels cache listings without callbacks. */
  [[nodiscard]] uint32_t get_revision() const;

private:
  Result<nlohmann::json> read_meta_json(const std::string& asset_path) const;

  IFileSystem* file_system;
  AssetManager* asset_manager;
  uint32_t revision = 0;
};

} // namespace mole
