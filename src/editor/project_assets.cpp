#include "editor/project_assets.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/asset_tree.hpp"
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

  // Attempt to clean up meta file and cooked assets if meta exists
  if (auto r_json = read_meta_json(asset_path)) {
    if (auto r_cooked_assets = parse_cooked_assets(r_json.value())) {
      for (const AssetRef& cooked_asset : r_cooked_assets.value()) {
        asset_manager->unload(cooked_asset.uuid);

        auto r_remove_cooked = file_system->remove("assets://" + cooked_asset.uuid.to_string() + ".asset");
        if (!r_remove_cooked) {
          logger->warn(r_remove_cooked.failure(), "Failed to remove cooked asset '{}'", cooked_asset.uuid.to_string());
        }
      }
    }

    auto r_remove_meta = file_system->remove(asset_path + ".meta");
    if (!r_remove_meta) {
      logger->warn(r_remove_meta.failure(), "Failed to remove meta file '{}.meta'", asset_path);
    }
  }

  // Finally, remove the asset itself
  auto r_remove_asset = file_system->remove(asset_path);
  if (!r_remove_asset) {
    logger->warn(r_remove_asset.failure(), "Failed to remove asset '{}'", asset_path);
  }

  return mole::ok();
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
