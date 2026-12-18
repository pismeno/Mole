#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "resources/asset_types.hpp"
#include "utils/uuid.hpp"

namespace mole {

/** @brief Whether an asset source file has a usable .meta file. */
enum class EAssetFileState : uint8_t {
  META_READY,
  PENDING_META,
  INVALID_META
};

/** @brief A folder in the asset tree. Paths are relative to `project://assets/`, `/`-separated, the root is "". */
struct AssetFolder {
  /** @brief Path relative to `project://assets/`, no leading or trailing slash; "" for the root. */
  std::string path;
  /** @brief Folder name; "" for the root. */
  std::string name;
  /** @brief Index of the parent folder, AssetTree::INVALID_INDEX for the root. */
  uint32_t parent;
  /** @brief Index of the first subfolder in AssetTree::folders. */
  uint32_t first_child;
  /** @brief Number of contiguous subfolders starting at first_child. */
  uint32_t child_count;
  /** @brief Index of the first file in AssetTree::files. */
  uint32_t first_file;
  /** @brief Number of contiguous files starting at first_file. */
  uint32_t file_count;
};

/** @brief An asset source file (never a .meta) in the asset tree. */
struct AssetFile {
  /** @brief File name including its extension. */
  std::string name;
  /** @brief Index of the containing folder in AssetTree::folders. */
  uint32_t folder;
  /** @brief Index of the first cooked asset in AssetTree::cooked. */
  uint32_t first_cooked;
  /** @brief Number of contiguous cooked assets starting at first_cooked. */
  uint32_t cooked_count;
  /** @brief Whether the .meta file exists and parsed successfully. */
  EAssetFileState state;
  /** @brief Opaque write time of the .meta file (equality only), 0 when there's no .meta. */
  uint64_t meta_write_time;
};

/**
 * @brief Read-only snapshot of project://assets/, folders breadth-first so children are contiguous.
 * Indices are only valid for one ProjectAssets revision; identify folders across revisions by path.
 */
struct AssetTree {
  static constexpr uint32_t INVALID_INDEX = UINT32_MAX;
  static constexpr uint32_t ROOT = 0;

  /** @brief All folders, breadth-first; folders[ROOT] is the root. */
  std::vector<AssetFolder> folders;
  /** @brief All source files, grouped by folder. */
  std::vector<AssetFile> files;
  /** @brief Cooked assets of all files, grouped by file. */
  std::vector<AssetRef> cooked;
  /** @brief Folder index by relative path. */
  std::unordered_map<std::string, uint32_t> folder_by_path;
  /** @brief File index by relative path. */
  std::unordered_map<std::string, uint32_t> file_by_path;

  /** @brief Folder index for a relative path, INVALID_INDEX if not found. */
  [[nodiscard]] uint32_t find_folder(std::string_view path) const;
  /** @brief File index for a relative path, INVALID_INDEX if not found. */
  [[nodiscard]] uint32_t find_file(std::string_view path) const;
  /** @brief Direct subfolders of a folder. */
  [[nodiscard]] std::span<const AssetFolder> children(uint32_t folder) const;
  /** @brief Files directly inside a folder. */
  [[nodiscard]] std::span<const AssetFile> files_in(uint32_t folder) const;
  /** @brief Index of the file that was cooked into the asset with this UUID, INVALID_INDEX if none. Linear scan. */
  [[nodiscard]] uint32_t find_file_of(UUID uuid) const;
  /** @brief Path of the file cooked into the asset with this UUID, or the UUID itself if no file in the tree has it. */
  [[nodiscard]] std::string label_of(UUID uuid) const;
  /** @brief Cooked assets of a file. */
  [[nodiscard]] std::span<const AssetRef> cooked_of(uint32_t file) const;
  /** @brief Path of a file relative to `project://assets/`. */
  [[nodiscard]] std::string file_path(uint32_t file) const;
};

} // mole
