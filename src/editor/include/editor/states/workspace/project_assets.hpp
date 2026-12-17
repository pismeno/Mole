#pragma once

#include <concepts>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/states/workspace/asset_tree.hpp"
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
  /**
   * @brief Deletes a source file, then unloads and deletes its cooked assets and its `.meta`; or deletes a folder with
   * everything in it, file by file (path relative to `project://assets/`). Fails if a source file or folder can't be
   * deleted; failing to clean up a `.meta` or cooked asset is only logged. A source file that is already gone is not a
   * failure: the FileWatcher calls this after the fact to clean up.
   */
  Result<void> remove(std::string_view path) const;
  /**
   * @brief Renames a source file together with its `.meta` (its cooked assets keep their UUIDs, so references stay
   * valid), or a folder, keeping it in the same parent folder (path relative to `project://assets/`). new_name is a
   * bare name: no path separators or characters Windows forbids, not "." or "..", no trailing dot or space, not a
   * `.meta`. Fails if the new name is taken.
   */
  Result<void> rename(std::string_view path, std::string_view new_name) const;
  /**
   * @brief Moves a source file with its `.meta`, or a folder, into the project's trash (`assets://trash/`), so it can
   * be restored with the same UUIDs. Its cooked assets are unloaded but stay on disk.
   * @return The trash path to pass to restore_from_trash or purge_from_trash.
   */
  Result<std::string> move_to_trash(std::string_view path) const;
  /** @brief Moves an entry from move_to_trash back to path (relative to `project://assets/`) and reloads its cooked assets that are in use. Fails if path is taken. */
  Result<void> restore_from_trash(std::string_view trash_path, std::string_view path) const;
  /** @brief Permanently deletes an entry from move_to_trash with its `.meta` and cooked assets, logging failures. */
  void purge_from_trash(std::string_view trash_path) const;
  /** @brief Permanently deletes everything in the trash. Call when a project opens, before syncing the cache: nothing can restore those entries anymore. */
  Result<void> clear_trash() const;
  /** @brief Creates or replaces a source file under project://assets/ (path relative to it; the parent folder must exist). Empty bytes create an empty file. Meta generation and cooking happen through the FileWatcher. */
  Result<void> write_bytes(std::string_view path, const std::vector<uint8_t>& bytes) const;
  /** @brief Creates an empty source file under project://assets/ (path relative to it; the parent folder must exist). An existing file is truncated. */
  Result<void> make_file(std::string_view path) const;
  /** @brief Rebuilds the asset tree from disk and bumps the revision on success, keeping the old tree on failure. Call whenever project://assets/ may have changed. */
  Result<void> rebuild_asset_tree();
  /** @brief rebuild_asset_tree right after a change made by the editor, logging a failure: the FileWatcher rebuilds again on its next event anyway. */
  void refresh_asset_tree();
  [[nodiscard]] uint32_t get_asset_tree_version() const;
  [[nodiscard]] const AssetTree& get_tree() const;

private:
  Result<nlohmann::json> read_meta_json(const std::string& asset_path) const;
  Result<AssetTree> build_tree() const;
  /** @brief remove for a full virtual path: remove_folder or remove_file. */
  Result<void> remove_entry(const std::string& virtual_path) const;
  /** @brief Moves a file with its `.meta` (if any) or a folder between full virtual paths; if the `.meta` can't follow, the file is moved back. */
  Result<void> move_entry(const std::string& from, const std::string& to) const;
  /** @brief Appends the cooked assets listed by the `.meta` of a file, or of every file in a folder (full virtual path). */
  void collect_cooked(const std::string& virtual_path, std::vector<AssetRef>& cooked) const;
  /** @brief remove for one source file (a full `project://assets/` path). */
  Result<void> remove_file(const std::string& asset_path) const;
  /** @brief remove for a folder (a full `project://assets/` path): its contents depth-first, then the folder itself. */
  Result<void> remove_folder(const std::string& asset_path) const;
  /** @brief Unloads and deletes the cooked assets listed in a source file's `.meta`, then the `.meta`, logging failures. No `.meta` is a no-op. */
  void remove_meta_and_cooked(const std::string& asset_path) const;

  uint32_t asset_tree_version = 0;
  AssetTree tree;

  IFileSystem* file_system;
  Logger* logger;
  AssetManager* asset_manager;
};

} // mole
