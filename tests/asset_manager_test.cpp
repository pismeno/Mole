#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/failure_format.hpp"
#include "utils/uuid.hpp"

using namespace mole;

TEST_CASE("AssetManager: acquire after unload uses pool without disk dependency") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_asset_mgr_test";
  std::filesystem::create_directories(temp_dir);

  fs->mount("assets", temp_dir);

  Logger logger;
  OSContext os_ctx{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };

  auto r_mgr = AssetManager::create(res_ctx);
  REQUIRE(r_mgr.is_ok());
  auto mgr = std::move(r_mgr).value();

  UUID test_uuid = UUID::generate_v4();
  std::filesystem::path file_path = temp_dir / (test_uuid.to_string() + ".asset");

  std::string payload = "Hello AssetManager";
  AssetHeader header{
      .magic = {'M', 'O', 'L', 'E'},
      .version = ASSET_CURRENT_VERSION,
      .asset_type = EAssetType::Text,
      .payload_size = static_cast<uint32_t>(payload.size())
  };

  {
    std::ofstream ofs(file_path, std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));
    ofs.write(payload.data(), payload.size());
  }

  // 1. Initial acquire loads asset from disk
  auto r_handle = mgr->acquire<TextAsset>(test_uuid);
  REQUIRE(r_handle.is_ok());
  AssetHandle<TextAsset> handle = std::move(r_handle).value();
  CHECK(handle.is_valid());
  CHECK(handle->as_string_view() == "Hello AssetManager");
  CHECK(handle.get_version() == 0);

  // 2. Remove file from disk to simulate cooked asset removal
  std::filesystem::remove(file_path);
  CHECK_FALSE(std::filesystem::exists(file_path));

  // 3. Unload the asset
  mgr->unload(test_uuid);
  CHECK_FALSE(handle.is_valid());
  CHECK(handle->as_string_view() == TextAsset::FALLBACK.as_string_view());
  CHECK(handle.get_version() == 1);

  // 4. Calling acquire after unload should NOT fail with chunk read error;
  // it should return the pool-tracked handle with fallback resolution
  auto r_handle2 = mgr->acquire<TextAsset>(test_uuid);
  REQUIRE(r_handle2.is_ok());
  AssetHandle<TextAsset> handle2 = std::move(r_handle2).value();
  CHECK_FALSE(handle2.is_valid());
  CHECK(handle2->as_string_view() == TextAsset::FALLBACK.as_string_view());
  CHECK(handle2.get_version() == 1);

  // 5. Acquiring with incompatible type fails with pool type mismatch
  auto r_bad_type = mgr->acquire<ImageAsset>(test_uuid);
  CHECK_FALSE(r_bad_type.is_ok());

  // 6. Restoring file and calling reload restores state to Loaded and bumps version
  std::string reloaded_payload = "Reloaded Content";
  header.payload_size = static_cast<uint32_t>(reloaded_payload.size());
  {
    std::ofstream ofs(file_path, std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));
    ofs.write(reloaded_payload.data(), reloaded_payload.size());
  }

  auto r_reload = mgr->reload(test_uuid);
  REQUIRE(r_reload.is_ok());
  CHECK(handle.is_valid());
  CHECK(handle->as_string_view() == "Reloaded Content");
  CHECK(handle.get_version() == 2);

  // Clean up
  std::filesystem::remove_all(temp_dir);
}

TEST_CASE("AssetManager: acquiring a missing asset yields a trace naming the asset") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_asset_mgr_trace_test";
  std::filesystem::create_directories(temp_dir);
  fs->mount("assets", temp_dir);

  Logger logger;
  OSContext os_ctx{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };

  auto r_mgr = AssetManager::create(res_ctx);
  REQUIRE(r_mgr.is_ok());
  auto mgr = std::move(r_mgr).value();

  UUID missing_uuid = UUID::generate_v4();
  auto r_handle = mgr->acquire<TextAsset>(missing_uuid);
  REQUIRE(!r_handle.is_ok());
  CHECK(r_handle.failure().trace().size() >= 2);

  std::string text = format_failure(r_handle.failure());
  CHECK(text.find("asset " + missing_uuid.to_string()) != std::string::npos);

  std::filesystem::remove_all(temp_dir);
}

TEST_CASE("AssetManager: an asset loaded into a released slot is valid") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_asset_mgr_slot_reuse_test";
  std::filesystem::create_directories(temp_dir);
  fs->mount("assets", temp_dir);

  Logger logger;
  OSContext os_ctx{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };

  auto r_mgr = AssetManager::create(res_ctx);
  REQUIRE(r_mgr.is_ok());
  auto mgr = std::move(r_mgr).value();

  auto write_text_asset = [&](UUID uuid, const std::string& payload) {
    AssetHeader header{
      .magic = {'M', 'O', 'L', 'E'},
      .version = ASSET_CURRENT_VERSION,
      .asset_type = EAssetType::Text,
      .payload_size = static_cast<uint32_t>(payload.size())
    };
    std::ofstream ofs(temp_dir / (uuid.to_string() + ".asset"), std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));
    ofs.write(payload.data(), payload.size());
  };

  UUID first_uuid = UUID::generate_v4();
  UUID second_uuid = UUID::generate_v4();
  write_text_asset(first_uuid, "first");
  write_text_asset(second_uuid, "second");

  {
    auto r_first = mgr->acquire<TextAsset>(first_uuid);
    REQUIRE(r_first.is_ok());
    AssetHandle<TextAsset> first = std::move(r_first).value();
    CHECK(first.is_valid());
  } // last handle released, the slot goes back to the free list

  auto r_second = mgr->acquire<TextAsset>(second_uuid);
  REQUIRE(r_second.is_ok());
  AssetHandle<TextAsset> second = std::move(r_second).value();
  CHECK(second.is_valid());
  CHECK(second->as_string_view() == "second");

  auto r_first_again = mgr->acquire<TextAsset>(first_uuid);
  REQUIRE(r_first_again.is_ok());
  AssetHandle<TextAsset> first_again = std::move(r_first_again).value();
  CHECK(first_again.is_valid());
  CHECK(first_again->as_string_view() == "first");

  std::filesystem::remove_all(temp_dir);
}

TEST_CASE("AssetManager: acquire_or_fallback registers a missing asset that reload brings back") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_asset_mgr_fallback_test";
  std::filesystem::remove_all(temp_dir);
  std::filesystem::create_directories(temp_dir);
  fs->mount("assets", temp_dir);

  Logger logger;
  OSContext os_ctx{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };
  auto r_mgr = AssetManager::create(res_ctx);
  REQUIRE(r_mgr.is_ok());
  auto mgr = std::move(r_mgr).value();

  const UUID test_uuid = UUID::generate_v4();

  // Nothing on disk: a handle to a pool entry that resolves to the fallback. Never a null handle, so callers like
  // MaterialPool::add (which rejects only null handles) can rely on it
  AssetHandle<TextAsset> handle = mgr->acquire_or_fallback<TextAsset>(test_uuid);
  CHECK_FALSE(handle.is_valid());
  CHECK_FALSE(handle.is_null());
  CHECK(handle.get_uuid() == test_uuid);
  CHECK(handle->as_string_view() == TextAsset::FALLBACK.as_string_view());
  CHECK(mgr->contains(test_uuid, EAssetType::Text));

  // A second fallback acquire shares the entry instead of registering another one
  AssetHandle<TextAsset> second = mgr->acquire_or_fallback<TextAsset>(test_uuid);
  CHECK(second == handle);

  // The cooked file appears (cooked, restored from the trash): reload swaps the real asset in for every handle
  std::string payload = "Back again";
  AssetHeader header{
    .magic = {'M', 'O', 'L', 'E'},
    .version = ASSET_CURRENT_VERSION,
    .asset_type = EAssetType::Text,
    .payload_size = static_cast<uint32_t>(payload.size())
  };
  {
    std::ofstream ofs(temp_dir / (test_uuid.to_string() + ".asset"), std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));
    ofs.write(payload.data(), payload.size());
  }
  REQUIRE(mgr->reload(test_uuid).is_ok());
  CHECK(handle.is_valid());
  CHECK(handle->as_string_view() == "Back again");
  CHECK(second->as_string_view() == "Back again");
  CHECK(handle.get_version() == 1);

  // Releasing every handle frees the entry
  handle = {};
  second = {};
  CHECK_FALSE(mgr->contains(test_uuid, EAssetType::Text));

  std::filesystem::remove_all(temp_dir);
}

TEST_CASE("AssetHandle: a null handle resolves to the fallback") {
  AssetHandle<FragmentShaderAsset> handle;
  CHECK(handle.is_null());
  CHECK_FALSE(handle.is_valid());
  CHECK(&handle.get() == &FragmentShaderAsset::FALLBACK);
  CHECK(handle->get_size_bytes() == FragmentShaderAsset::FALLBACK.get_size_bytes());
  CHECK(handle.get_version() == 0);
  CHECK(handle.get_uuid().is_nil());

  SUBCASE("copies and moved-from handles stay null") {
    AssetHandle<FragmentShaderAsset> copy = handle;
    CHECK(copy.is_null());
    AssetHandle<FragmentShaderAsset> moved = std::move(copy);
    CHECK(moved.is_null());
    CHECK(copy.is_null());
  }
}
