#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "editor/editor_context.hpp"
#include "editor/project_assets.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/resources_context.hpp"

using namespace mole;

TEST_CASE("ProjectAssets: write_bytes and remove") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_project_assets_test";
  std::filesystem::remove_all(temp_dir);
  std::filesystem::create_directories(temp_dir / "assets");
  fs->mount("project", temp_dir);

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
  res_ctx.asset_manager = mgr.get();

  EditorContext editor_ctx{
    .os_context = &os_ctx,
    .resources_context = &res_ctx
  };
  ProjectAssets assets(editor_ctx);

  SUBCASE("round trip") {
    REQUIRE(assets.write_bytes("a.txt", {1, 2, 3}).is_ok());
    auto r_read = fs->read_bytes("project://assets/a.txt");
    REQUIRE(r_read.is_ok());
    CHECK(std::move(r_read).value() == std::vector<uint8_t>{1, 2, 3});
  }

  SUBCASE("overwrite truncates the old content") {
    REQUIRE(assets.write_bytes("a.txt", {1, 2, 3}).is_ok());
    REQUIRE(assets.write_bytes("a.txt", {9}).is_ok());
    auto r_read = fs->read_bytes("project://assets/a.txt");
    REQUIRE(r_read.is_ok());
    CHECK(std::move(r_read).value() == std::vector<uint8_t>{9});
  }

  SUBCASE("empty bytes create an empty file") {
    REQUIRE(assets.write_bytes("empty.txt", {}).is_ok());
    REQUIRE(std::filesystem::exists(temp_dir / "assets" / "empty.txt"));
    CHECK(std::filesystem::file_size(temp_dir / "assets" / "empty.txt") == 0);
  }

  SUBCASE("subfolder") {
    std::filesystem::create_directories(temp_dir / "assets" / "sub");
    REQUIRE(assets.write_bytes("sub/b.txt", {4, 5}).is_ok());
    auto r_read = fs->read_bytes("project://assets/sub/b.txt");
    REQUIRE(r_read.is_ok());
    CHECK(std::move(r_read).value() == std::vector<uint8_t>{4, 5});
  }

  SUBCASE("missing parent folder fails") {
    CHECK_FALSE(assets.write_bytes("missing/b.txt", {1}).is_ok());
  }

  SUBCASE("rejected paths") {
    std::filesystem::create_directories(temp_dir / "assets" / "sub");
    for (std::string_view path : {"", "a.txt.meta", "../escape.txt", "sub/../../escape.txt", "/abs.txt", "C:/abs.txt", "project://assets/x.txt"}) {
      CAPTURE(path);
      CHECK_FALSE(assets.write_bytes(path, {1}).is_ok());
    }
    CHECK_FALSE(std::filesystem::exists(temp_dir / "escape.txt"));
  }

  SUBCASE("make_file") {
    REQUIRE(assets.make_file("made.txt").is_ok());
    REQUIRE(std::filesystem::exists(temp_dir / "assets" / "made.txt"));
    CHECK(std::filesystem::file_size(temp_dir / "assets" / "made.txt") == 0);
    CHECK_FALSE(assets.make_file("../escape.txt").is_ok());
    CHECK_FALSE(assets.make_file("made.txt.meta").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "escape.txt"));
  }

  SUBCASE("remove") {
    REQUIRE(assets.write_bytes("a.txt", {1, 2, 3}).is_ok());
    CHECK_FALSE(assets.remove("../escape.txt").is_ok());
    CHECK_FALSE(assets.remove("a.txt.meta").is_ok());
    REQUIRE(assets.remove("a.txt").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
  }

  SUBCASE("get_real_path") {
    for (std::string_view path : {"", "x.meta", "project://a", "../a"}) {
      CAPTURE(path);
      CHECK_FALSE(assets.get_real_path(path).is_ok());
    }
    auto r_real = assets.get_real_path("sub/b.txt");
    REQUIRE(r_real.is_ok());
    CHECK(std::move(r_real).value().lexically_normal() == (temp_dir / "assets" / "sub" / "b.txt").lexically_normal());
  }

  std::filesystem::remove_all(temp_dir);
}
