#include "editor/states/workspace/project_assets.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/states/workspace/asset_tree.hpp"
#include "editor/editor_context.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

namespace {

constexpr std::string_view ASSETS_ROOT = "project://assets/";
constexpr std::string_view META_SUFFIX = ".meta";
/** @brief Deleted entries wait here for undo. In the cache, which is project-local and never part of the asset tree. */
constexpr std::string_view TRASH_DIR = "assets://trash";

std::string to_asset_path(std::string_view path) {
  return std::string(ASSETS_ROOT).append(path);
}

/** @brief to_asset_path for paths from callers: rejects empty, .meta, absolute/virtual paths and any ".." element. */
Result<std::string> to_checked_asset_path(std::string_view path) {
  if (path.empty()) return mole::fail("Asset path is empty");
  if (path.ends_with(".meta")) return mole::fail(std::format("Asset path '{}' is a .meta file, not an asset", path));
  if (path.find("://") != std::string_view::npos) return mole::fail(std::format("Asset path '{}' must be relative to project://assets/, not a virtual path", path));

  std::filesystem::path fs_path(path);
  if (fs_path.has_root_name() || fs_path.has_root_directory()) return mole::fail(std::format("Asset path '{}' must be relative, not absolute", path));
  for (const std::filesystem::path& element : fs_path) {
    if (element == "..") return mole::fail(std::format("Asset path '{}' must not contain '..'", path));
  }

  return to_asset_path(path);
}

/** @brief Checks a new file or folder name: a bare name Windows accepts, never a .meta file. */
Result<void> check_entry_name(std::string_view name) {
  if (name.empty()) return mole::fail("Name is empty");
  if (name == "." || name == "..") return mole::fail(std::format("'{}' is not a valid name", name));
  for (char c : name) {
    if (static_cast<unsigned char>(c) < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) {
      return mole::fail(std::format("Name '{}' contains a character that file names can't contain", name));
    }
  }
  if (name.back() == '.' || name.back() == ' ') return mole::fail(std::format("Name '{}' must not end with a dot or a space", name));
  if (name.ends_with(META_SUFFIX)) return mole::fail(std::format("Name '{}' is a .meta file, not an asset", name));
  return mole::ok();
}

/** @brief Joins a relative folder path and an entry name with '/', the root folder being "". */
std::string join(std::string_view parent, std::string_view name) {
  if (parent.empty()) return std::string(name);
  return std::string(parent).append("/").append(name);
}

/** @brief ASCII case-insensitive name ordering, with exact comparison as a tie-break. */
bool name_less(const std::string& a, const std::string& b) {
  auto lower = [](unsigned char c) { return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c; };
  size_t n = std::min(a.size(), b.size());
  for (size_t i = 0; i < n; ++i) {
    unsigned char ca = lower(static_cast<unsigned char>(a[i]));
    unsigned char cb = lower(static_cast<unsigned char>(b[i]));
    if (ca != cb) return ca < cb;
  }
  if (a.size() != b.size()) return a.size() < b.size();
  return a < b;
}

/** @brief Extracts the cooked asset entries from a parsed .meta file, skipping malformed entries. */
Result<std::vector<AssetRef>> parse_cooked_assets(const nlohmann::json& json) {
  auto cooked_assets_it = json.find("cooked_assets");
  if (cooked_assets_it == json.end() || !cooked_assets_it->is_array()) {
    return mole::fail("Asset's .meta file does not contain an array of cooked assets");
  }

  std::vector<AssetRef> assets;
  assets.reserve(cooked_assets_it->size());

  for (const auto& cooked_asset_recipe : *cooked_assets_it) {
    if (!cooked_asset_recipe.is_object()) continue;

    auto uuid_it = cooked_asset_recipe.find("uuid");
    auto type_it = cooked_asset_recipe.find("type");
    if (uuid_it == cooked_asset_recipe.end() || !uuid_it->is_string()) continue;
    if (type_it == cooked_asset_recipe.end() || !type_it->is_number_unsigned()) continue;

    assets.push_back(AssetRef{
      .uuid = UUID::from_string(uuid_it->get<std::string>()),
      .type = static_cast<EAssetType>(type_it->get<uint32_t>())
    });
  }

  return assets;
}

} // namespace

ProjectAssets::ProjectAssets(const EditorContext& context) :
  file_system(context.os_context->file_system),
  logger(context.os_context->logger),
  asset_manager(context.resources_context->asset_manager) {}

uint32_t ProjectAssets::get_asset_tree_version() const {
  return asset_tree_version;
}

Result<void> ProjectAssets::rebuild_asset_tree() {
  MOLE_TRY_ASSIGN(AssetTree next, build_tree());
  tree = std::move(next);
  ++asset_tree_version;
  return mole::ok();
}

const AssetTree& ProjectAssets::get_tree() const {
  return tree;
}

Result<AssetTree> ProjectAssets::build_tree() const {
  AssetTree next;
  next.folders.push_back(AssetFolder{
    .path = "",
    .name = "",
    .parent = AssetTree::INVALID_INDEX,
    .first_child = 0,
    .child_count = 0,
    .first_file = 0,
    .file_count = 0
  });
  next.folder_by_path.emplace("", AssetTree::ROOT);

  // next.folders doubles as the breadth-first queue; only access the current folder via next.folders[i]
  for (uint32_t i = 0; i < next.folders.size(); ++i) {
    std::string folder_path = next.folders[i].path;
    next.folders[i].first_child = static_cast<uint32_t>(next.folders.size());
    next.folders[i].first_file = static_cast<uint32_t>(next.files.size());

    auto r_list = file_system->list_dir(to_asset_path(folder_path));
    if (!r_list) {
      if (i == AssetTree::ROOT) MOLE_TRY(std::move(r_list), "assets root");
      logger->warn(r_list.failure(), "Failed to list asset folder '{}'", folder_path);
      continue;
    }

    std::vector<DirEntry> entries = std::move(r_list).value();
    std::vector<std::string> subfolders;
    std::vector<std::string> source_files;
    std::unordered_map<std::string, uint64_t> meta_write_times;
    for (DirEntry& entry : entries) {
      if (entry.type == EDirEntryType::DIRECTORY) {
        subfolders.push_back(std::move(entry.name));
      } else if (entry.type == EDirEntryType::FILE) {
        if (entry.name.ends_with(".meta")) {
          meta_write_times.emplace(std::move(entry.name), entry.last_write_time);
        } else {
          source_files.push_back(std::move(entry.name));
        }
      }
    }
    std::sort(subfolders.begin(), subfolders.end(), name_less);
    std::sort(source_files.begin(), source_files.end(), name_less);

    next.folders[i].child_count = static_cast<uint32_t>(subfolders.size());
    for (std::string& name : subfolders) {
      std::string path = join(folder_path, name);
      next.folder_by_path.emplace(path, static_cast<uint32_t>(next.folders.size()));
      next.folders.push_back(AssetFolder{
        .path = std::move(path),
        .name = std::move(name),
        .parent = i,
        .first_child = 0,
        .child_count = 0,
        .first_file = 0,
        .file_count = 0
      });
    }

    next.folders[i].file_count = static_cast<uint32_t>(source_files.size());
    for (std::string& name : source_files) {
      std::string rel_path = join(folder_path, name);
      next.file_by_path.emplace(rel_path, static_cast<uint32_t>(next.files.size()));

      AssetFile file{
        .name = std::move(name),
        .folder = i,
        .first_cooked = static_cast<uint32_t>(next.cooked.size()),
        .cooked_count = 0,
        .state = EAssetFileState::PENDING_META,
        .meta_write_time = 0
      };

      auto meta_it = meta_write_times.find(file.name + ".meta");
      if (meta_it != meta_write_times.end()) {
        file.meta_write_time = meta_it->second;

        // Only READY parses are reused; INVALID_META may have been caught mid-write, so it's always re-parsed
        uint32_t prev_index = tree.find_file(rel_path);
        if (prev_index != AssetTree::INVALID_INDEX && tree.files[prev_index].state == EAssetFileState::META_READY && tree.files[prev_index].meta_write_time == file.meta_write_time) {
          std::span<const AssetRef> prev_cooked = tree.cooked_of(prev_index);
          next.cooked.insert(next.cooked.end(), prev_cooked.begin(), prev_cooked.end());
          file.cooked_count = static_cast<uint32_t>(prev_cooked.size());
          file.state = EAssetFileState::META_READY;
        } else {
          file.state = EAssetFileState::INVALID_META;
          if (auto r_json = read_meta_json(to_asset_path(rel_path))) {
            if (auto r_cooked = parse_cooked_assets(r_json.value())) {
              next.cooked.insert(next.cooked.end(), r_cooked.value().begin(), r_cooked.value().end());
              file.cooked_count = static_cast<uint32_t>(r_cooked.value().size());
              file.state = EAssetFileState::META_READY;
            }
          }
        }
      }

      next.files.push_back(std::move(file));
    }
  }

  return next;
}

Result<nlohmann::json> ProjectAssets::read_meta_json(const std::string& asset_path) const {
  MOLE_TRY_ASSIGN(std::vector<uint8_t> bytes, file_system->read_bytes(asset_path + ".meta"));
  nlohmann::json json = nlohmann::json::parse(bytes, nullptr, false);

  if (json.is_discarded()) {
    return mole::fail("Failed to parse JSON from asset's .meta file");
  }

  return json;
}

Result<UUID> ProjectAssets::resolve(std::string_view path, EAssetType asset_type) const {
  uint32_t file = tree.find_file(path);
  if (file == AssetTree::INVALID_INDEX) return mole::fail("Asset path '" + std::string(path) + "' does not represent an asset");

  for (const AssetRef& cooked : tree.cooked_of(file)) {
    if (cooked.type == asset_type) return cooked.uuid;
  }

  return mole::fail("Asset '" + std::string(path) + "' does not contain a cooked asset of the requested type");
}

Result<std::filesystem::path> ProjectAssets::get_real_path(std::string_view path) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY_ASSIGN(std::filesystem::path real_path, file_system->resolve(asset_path));
  return real_path;
}

Result<void> ProjectAssets::remove(std::string_view path) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(remove_entry(asset_path), "asset {}", path);
  return mole::ok();
}

Result<void> ProjectAssets::remove_entry(const std::string& virtual_path) const {
  MOLE_TRY_ASSIGN(bool is_folder, file_system->is_dir(virtual_path));
  if (is_folder) {
    MOLE_TRY(remove_folder(virtual_path));
  } else {
    MOLE_TRY(remove_file(virtual_path));
  }
  return mole::ok();
}

Result<void> ProjectAssets::remove_file(const std::string& asset_path) const {
  MOLE_TRY_ASSIGN(bool source_exists, file_system->exists(asset_path));
  // The source goes first: if it can't be deleted, it keeps its .meta and with it the UUIDs that references use.
  // A missing source is the documented FileWatcher path (it reports the delete after the fact), only the rest is left
  if (source_exists) {
    MOLE_TRY(file_system->remove(asset_path));
  }
  remove_meta_and_cooked(asset_path);
  return mole::ok();
}

Result<void> ProjectAssets::remove_folder(const std::string& asset_path) const {
  MOLE_TRY_ASSIGN(std::vector<DirEntry> entries, file_system->list_dir(asset_path));
  std::unordered_set<std::string_view> names;
  for (const DirEntry& entry : entries) {
    names.insert(entry.name);
  }

  // Independent entries: each failure is logged with its path, the folder itself then fails to delete as it isn't empty
  for (const DirEntry& entry : entries) {
    const std::string entry_path = asset_path + "/" + entry.name;
    Result<void> r_remove;
    switch (entry.type) {
      case EDirEntryType::DIRECTORY:
        r_remove = remove_folder(entry_path);
        break;
      case EDirEntryType::LINK:
        // Deletes only the link, never what it points to
        r_remove = file_system->remove(entry_path);
        break;
      case EDirEntryType::FILE:
        if (!entry.name.ends_with(META_SUFFIX)) {
          r_remove = remove_file(entry_path);
        } else if (!names.contains(std::string_view(entry.name).substr(0, entry.name.size() - META_SUFFIX.size()))) {
          // An orphaned .meta; one with a source file is deleted together with it
          remove_meta_and_cooked(entry_path.substr(0, entry_path.size() - META_SUFFIX.size()));
        }
        break;
    }
    if (!r_remove) {
      logger->error(r_remove.failure(), "Failed to delete '{}'", entry_path);
    }
  }

  MOLE_TRY(file_system->remove(asset_path));
  return mole::ok();
}

void ProjectAssets::remove_meta_and_cooked(const std::string& asset_path) const {
  // No .meta (or an unreadable one) is the documented normal path: there is nothing cooked to clean up
  auto r_json = read_meta_json(asset_path);
  if (!r_json) return;

  if (auto r_cooked_assets = parse_cooked_assets(r_json.value())) {
    for (const AssetRef& cooked_asset : r_cooked_assets.value()) {
      asset_manager->unload(cooked_asset.uuid);

      auto r_remove_cooked = file_system->remove("assets://" + cooked_asset.uuid.to_string() + ".asset");
      if (!r_remove_cooked) {
        logger->warn(r_remove_cooked.failure(), "Failed to remove cooked asset '{}'", cooked_asset.uuid.to_string());
      }
    }
  }

  auto r_remove_meta = file_system->remove(asset_path + std::string(META_SUFFIX));
  if (!r_remove_meta) {
    logger->warn(r_remove_meta.failure(), "Failed to remove meta file '{}.meta'", asset_path);
  }
}

Result<void> ProjectAssets::rename(std::string_view path, std::string_view new_name) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(check_entry_name(new_name), "renaming asset {}", path);

  size_t slash = path.rfind('/');
  std::string new_path = join(slash == std::string_view::npos ? std::string_view() : path.substr(0, slash), new_name);
  if (new_path == path) return mole::ok();
  MOLE_TRY_ASSIGN(std::string new_asset_path, to_checked_asset_path(new_path));
  MOLE_TRY(move_entry(asset_path, new_asset_path), "asset {}", path);
  return mole::ok();
}

Result<std::string> ProjectAssets::move_to_trash(std::string_view path) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(file_system->make_dirs(TRASH_DIR));
  // A fresh name for every trashed entry, so the same path can be in the trash several times
  std::string trash_path = std::string(TRASH_DIR) + "/" + UUID::generate_v4().to_string();
  MOLE_TRY(move_entry(asset_path, trash_path), "asset {}", path);

  // The cooked assets stay on disk for restore_from_trash; until then the asset is missing, like a deleted one
  std::vector<AssetRef> cooked;
  collect_cooked(trash_path, cooked);
  for (const AssetRef& asset : cooked) {
    asset_manager->unload(asset.uuid, asset.type);
  }
  return trash_path;
}

Result<void> ProjectAssets::restore_from_trash(std::string_view trash_path, std::string_view path) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(move_entry(std::string(trash_path), asset_path), "asset {}", path);

  // Assets in use were marked missing by move_to_trash, bring them back; the others load on first use
  std::vector<AssetRef> cooked;
  collect_cooked(asset_path, cooked);
  for (const AssetRef& asset : cooked) {
    if (!asset_manager->contains(asset.uuid, asset.type)) continue;
    auto r_reload = asset_manager->reload(asset.uuid, asset.type);
    if (!r_reload) {
      logger->warn(r_reload.failure(), "Failed to reload restored asset {} ({})", path, asset.uuid.to_string());
    }
  }
  return mole::ok();
}

void ProjectAssets::purge_from_trash(std::string_view trash_path) const {
  auto r_purge = remove_entry(std::string(trash_path));
  if (!r_purge) {
    logger->error(r_purge.failure(), "Failed to purge '{}' from the trash", trash_path);
  }
}

Result<void> ProjectAssets::clear_trash() const {
  MOLE_TRY_ASSIGN(bool has_trash, file_system->exists(TRASH_DIR));
  if (!has_trash) return mole::ok();
  MOLE_TRY(remove_folder(std::string(TRASH_DIR)), "trash");
  return mole::ok();
}

void ProjectAssets::refresh_asset_tree() {
  // Keeping the old tree is the fallback: the FileWatcher rebuilds it again on its next change
  auto r_rebuild = rebuild_asset_tree();
  if (!r_rebuild) {
    logger->warn(r_rebuild.failure(), "Failed to refresh the asset tree");
  }
}

Result<void> ProjectAssets::move_entry(const std::string& from, const std::string& to) const {
  MOLE_TRY_ASSIGN(bool is_folder, file_system->is_dir(from));
  MOLE_TRY_ASSIGN(bool has_meta, file_system->exists(from + std::string(META_SUFFIX)));
  // A folder's .meta files move with it
  MOLE_TRY(file_system->rename(from, to));
  if (is_folder || !has_meta) return mole::ok();

  auto r_move_meta = file_system->rename(from + std::string(META_SUFFIX), to + std::string(META_SUFFIX));
  if (!r_move_meta) {
    // Move the source back so it stays next to its .meta, and with it the UUIDs that references use
    auto r_move_back = file_system->rename(to, from);
    if (!r_move_back) {
      logger->error(r_move_back.failure(), "Failed to move '{}' back to '{}' after its .meta could not be moved", to, from);
    }
    MOLE_TRY(std::move(r_move_meta));
  }
  return mole::ok();
}

void ProjectAssets::collect_cooked(const std::string& virtual_path, std::vector<AssetRef>& cooked) const {
  auto append_from_meta = [&](const std::string& source_path) {
    // No .meta (or an unreadable one) is the documented normal path: nothing was cooked
    if (auto r_json = read_meta_json(source_path)) {
      if (auto r_cooked = parse_cooked_assets(r_json.value())) {
        cooked.insert(cooked.end(), r_cooked.value().begin(), r_cooked.value().end());
      }
    }
  };

  auto r_is_folder = file_system->is_dir(virtual_path);
  if (!r_is_folder || !r_is_folder.value()) {
    append_from_meta(virtual_path);
    return;
  }

  auto r_list = file_system->list_dir(virtual_path);
  if (!r_list) {
    logger->warn(r_list.failure(), "Failed to list '{}' for its cooked assets", virtual_path);
    return;
  }
  for (const DirEntry& entry : r_list.value()) {
    if (entry.type == EDirEntryType::DIRECTORY) {
      collect_cooked(virtual_path + "/" + entry.name, cooked);
    } else if (entry.type == EDirEntryType::FILE && entry.name.ends_with(META_SUFFIX)) {
      append_from_meta(virtual_path + "/" + entry.name.substr(0, entry.name.size() - META_SUFFIX.size()));
    }
  }
}

Result<void> ProjectAssets::write_bytes(std::string_view path, const std::vector<uint8_t>& bytes) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(file_system->write_bytes(asset_path, bytes), "asset {}", path);
  return mole::ok();
}

Result<void> ProjectAssets::make_file(std::string_view path) const {
  MOLE_TRY_ASSIGN(std::string asset_path, to_checked_asset_path(path));
  MOLE_TRY(file_system->make_file(asset_path), "asset {}", path);
  return mole::ok();
}

} // mole
