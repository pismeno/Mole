#include "editor/project_assets.hpp"

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/editor_context.hpp"
#include "osal/ifile_system.hpp"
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

/** @brief Extracts the cooked asset entries from a parsed .meta file, skipping malformed entries. */
Result<std::vector<AssetInfo>> parse_cooked_assets_infos(const nlohmann::json& json, const std::string file_name) {
  MOLE_TRY_ASSIGN(auto asset_refs, parse_cooked_assets(json));
  std::vector<AssetInfo> assets;
  for (const auto& asset_ref : asset_refs) {
    assets.push_back(AssetInfo{
      .file_name = file_name,
      .asset = asset_ref
    });
  }

  return assets;
}

} // namespace

ProjectAssets::ProjectAssets(const EditorContext& context) :
  file_system(context.os_context->file_system),
  asset_manager(context.resources_context->asset_manager) {}

void ProjectAssets::mark_dirty() {
  ++revision;
}

uint32_t ProjectAssets::get_revision() const {
  return revision;
}

Result<nlohmann::json> ProjectAssets::read_meta_json(const std::string& asset_path) const {
  auto r_read_bytes = file_system->read_bytes(asset_path + ".meta");
  if (!r_read_bytes) return mole::fail("Failed to read asset's .meta file: " + r_read_bytes.error());

  std::vector<uint8_t> bytes = std::move(r_read_bytes).value();
  nlohmann::json json = nlohmann::json::parse(bytes, nullptr, false);

  if (json.is_discarded()) {
    return mole::fail("Failed to parse JSON from asset's .meta file");
  }

  return json;
}

Result<UUID> ProjectAssets::resolve(std::string_view path, EAssetType asset_type) const {
  MOLE_TRY_ASSIGN(bool is_file, file_system->is_file(to_asset_path(path)));
  if (!is_file) return mole::fail("Asset path '" + std::string(path) + "' does not represent an asset");

  MOLE_TRY_ASSIGN(std::vector<UUID> uuids, get_cooked_uuids(path, asset_type));

  if (uuids.empty()) {
    return mole::fail("Asset '" + std::string(path) + "' does not contain a cooked asset of the requested type");
  }

  return uuids.front();
}

Result<std::vector<UUID>> ProjectAssets::get_cooked_uuids(std::string_view path, EAssetType asset_type) const {
  MOLE_TRY_ASSIGN(std::vector<AssetInfo> assets, get_cooked_assets(path));

  std::vector<UUID> uuids;
  for (const AssetInfo& asset_info : assets) {
    if (asset_info.asset.type == asset_type) uuids.push_back(asset_info.asset.uuid);
  }

  return uuids;
}

Result<std::vector<AssetInfo>> ProjectAssets::get_cooked_assets(std::string_view path) const {
  std::string asset_path = to_asset_path(path);

  MOLE_TRY_ASSIGN(bool is_dir, file_system->is_dir(asset_path));
  if (!is_dir) {
    MOLE_TRY_ASSIGN(bool is_file, file_system->is_file(asset_path));
    if (!is_file || asset_path.ends_with(".meta")) {
      return mole::fail("Asset path '" + std::string(path) + "' does not represent an asset or a directory");
    }
    auto r_resolve_asset = file_system->resolve(asset_path);
    assert(r_resolve_asset);
    std::string file_name = r_resolve_asset.value().filename().string();

    MOLE_TRY_ASSIGN(nlohmann::json json, read_meta_json(asset_path));
    return parse_cooked_assets_infos(json, std::move(file_name));
  }

  MOLE_TRY_ASSIGN(std::filesystem::path dir_path, file_system->resolve(asset_path));
  if (!asset_path.ends_with('/')) asset_path.push_back('/');

  std::vector<AssetInfo> assets;
  std::error_code ec;
  for (std::filesystem::recursive_directory_iterator it(dir_path, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code entry_ec;
    if (!it->is_regular_file(entry_ec) || it->path().extension() == ".meta") continue;

    std::filesystem::path rel_path = std::filesystem::relative(it->path(), dir_path, entry_ec);
    if (entry_ec) continue;

    // Assets without a (valid) .meta file yet are pending meta generation, so they are skipped
    auto r_json = read_meta_json(asset_path + rel_path.generic_string());
    if (!r_json) continue;
    auto r_cooked_assets = parse_cooked_assets_infos(r_json.value(), rel_path.filename().string());
    if (!r_cooked_assets) continue;

    std::vector<AssetInfo> cooked_assets = std::move(r_cooked_assets).value();
    assets.insert(assets.end(), cooked_assets.begin(), cooked_assets.end());
  }
  if (ec) return mole::fail("Failed to iterate asset directory '" + std::string(path) + "': " + ec.message());

  return assets;
}

Result<std::vector<UUID>> ProjectAssets::get_all_cooked_uuids(EAssetType asset_type) const {
  MOLE_TRY_ASSIGN(std::vector<AssetInfo> assets, get_all_cooked_assets());

  std::vector<UUID> uuids;
  for (const AssetInfo& asset_info : assets) {
    if (asset_info.asset.type == asset_type) uuids.push_back(asset_info.asset.uuid);
  }

  return uuids;
}

Result<std::vector<AssetInfo>> ProjectAssets::get_all_cooked_assets() const {
  return get_cooked_assets("");
}

Result<void> ProjectAssets::remove(std::string_view path) const {
  std::string asset_path = to_asset_path(path);

  if (asset_path.ends_with(".meta")) {
    return mole::fail("Asset path '" + asset_path + "' does not represent an asset");
  }

  // Attempt to clean up meta file and cooked assets if meta exists
  if (auto r_json = read_meta_json(asset_path)) {
    if (auto r_cooked_assets = parse_cooked_assets(r_json.value())) {
      for (const AssetRef& cooked_asset : r_cooked_assets.value()) {
        asset_manager->unload(cooked_asset.uuid);

        auto r_remove_cooked = file_system->remove("assets://" + cooked_asset.uuid.to_string() + ".asset");
        if (!r_remove_cooked) {
          std::cout << "Warning: Failed to remove cooked asset '" << cooked_asset.uuid.to_string() << "': " << r_remove_cooked.error() << std::endl;
        }
      }
    }

    auto r_remove_meta = file_system->remove(asset_path + ".meta");
    if (!r_remove_meta) {
      std::cout << "Warning: Failed to remove meta file: " << r_remove_meta.error() << std::endl;
    }
  }

  // Finally, remove the asset itself
  auto r_remove_asset = file_system->remove(asset_path);
  if (!r_remove_asset) {
    std::cout << "Warning: Failed to remove asset: " << r_remove_asset.error() << std::endl;
  }

  return mole::ok();
}

Result<void> ProjectAssets::make_file(std::string_view path) const {
  return file_system->make_file(to_asset_path(path));
}

} // mole
