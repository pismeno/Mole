#pragma once

#include <concepts>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/asset_tree.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

struct EditorContext;
class AssetManager;
class IFileSystem;
class Logger;


class ProjectAssets {
public:
  explicit ProjectAssets(const EditorContext& context);
  ~ProjectAssets() = default;

  template <std::derived_from<Asset> T>
  Result<UUID> resolve(std::string_view path) const {
    return resolve(path, T::ASSET_TYPE);
  }
  /** @brief UUID of the first asset of the given type cooked from a file (path relative to `project://assets/`), looked up in the asset tree. */
  Result<UUID> resolve(std::string_view path, EAssetType asset_type) const;
  /** @brief Real filesystem path of a file or folder (path relative to `project://assets/`). */
  [[nodiscard]] Result<std::filesystem::path> get_real_path(std::string_view path) const;
  /** @brief Unloads and deletes the cooked assets, the `.meta` and the source file (path relative to `project://assets/`). */
  Result<void> remove(std::string_view path) const;
  /** @brief Creates or replaces a source file under project://assets/ (path relative to it; the parent folder must exist). Empty bytes create an empty file. Meta generation and cooking happen through the FileWatcher. */
  Result<void> write_bytes(std::string_view path, const std::vector<uint8_t>& bytes) const;
  /** @brief Creates an empty source file under project://assets/ (path relative to it; the parent folder must exist). An existing file is truncated. */
  Result<void> make_file(std::string_view path) const;
  /** @brief Rebuilds the asset tree from disk and bumps the revision on success, keeping the old tree on failure. Call whenever project://assets/ may have changed. */
  Result<void> rebuild_asset_tree();
  [[nodiscard]] uint32_t get_asset_tree_version() const;
  [[nodiscard]] const AssetTree& get_tree() const;

private:
  Result<nlohmann::json> read_meta_json(const std::string& asset_path) const;
  Result<AssetTree> build_tree() const;

  IFileSystem* file_system;
  Logger* logger;
  AssetManager* asset_manager;
  uint32_t asset_tree_version = 0;
  AssetTree tree;
};

} // namespace mole
