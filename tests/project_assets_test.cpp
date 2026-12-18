#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "editor/editor_context.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/resources_context.hpp"

using namespace mole;

namespace {

constexpr std::string_view COOKED_UUID = "00000000-0000-0000-0000-000000000001";
constexpr std::string_view OTHER_UUID = "00000000-0000-0000-0000-000000000002";

void write_file(const std::filesystem::path& path) {
  std::ofstream(path) << "x";
}

/** @brief A .meta listing one cooked asset. */
void write_meta(const std::filesystem::path& path, std::string_view uuid) {
  std::ofstream(path) << "{\"cooked_assets\": [{\"uuid\": \"" << uuid << "\", \"type\": 0}]}";
}

} // anonymous

TEST_CASE("ProjectAssets: write_bytes, remove and rename") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_project_assets_test";
  std::filesystem::remove_all(temp_dir);
  std::filesystem::create_directories(temp_dir / "assets");
  std::filesystem::create_directories(temp_dir / "cache");
  fs->mount("project", temp_dir);
  fs->mount("assets", temp_dir / "cache");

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

  SUBCASE("remove deletes the .meta and cooked assets") {
    write_file(temp_dir / "assets" / "a.txt");
    write_meta(temp_dir / "assets" / "a.txt.meta", COOKED_UUID);
    write_file(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset"));
    REQUIRE(assets.remove("a.txt").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt.meta"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset")));
  }

  SUBCASE("remove of an already deleted source cleans up after it") {
    write_meta(temp_dir / "assets" / "gone.txt.meta", COOKED_UUID);
    write_file(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset"));
    REQUIRE(assets.remove("gone.txt").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "gone.txt.meta"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset")));
  }

  SUBCASE("remove deletes a folder with everything in it") {
    std::filesystem::create_directories(temp_dir / "assets" / "dir" / "nested");
    write_file(temp_dir / "assets" / "dir" / "a.txt");
    write_meta(temp_dir / "assets" / "dir" / "a.txt.meta", COOKED_UUID);
    write_file(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset"));
    write_file(temp_dir / "assets" / "dir" / "nested" / "b.txt");
    write_meta(temp_dir / "assets" / "dir" / "nested" / "orphan.txt.meta", OTHER_UUID);
    write_file(temp_dir / "cache" / (std::string(OTHER_UUID) + ".asset"));
    write_file(temp_dir / "assets" / "kept.txt");

    REQUIRE(assets.remove("dir").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "dir"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset")));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "cache" / (std::string(OTHER_UUID) + ".asset")));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "kept.txt"));
  }

  SUBCASE("rename moves the .meta along and keeps cooked assets") {
    write_file(temp_dir / "assets" / "a.txt");
    write_meta(temp_dir / "assets" / "a.txt.meta", COOKED_UUID);
    REQUIRE(assets.rename("a.txt", "b.txt").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt.meta"));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "b.txt"));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "b.txt.meta"));
  }

  SUBCASE("rename without a .meta and inside a subfolder") {
    std::filesystem::create_directories(temp_dir / "assets" / "sub");
    write_file(temp_dir / "assets" / "sub" / "a.txt");
    REQUIRE(assets.rename("sub/a.txt", "b.txt").is_ok());
    CHECK(std::filesystem::exists(temp_dir / "assets" / "sub" / "b.txt"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "b.txt"));
  }

  SUBCASE("rename a folder") {
    std::filesystem::create_directories(temp_dir / "assets" / "dir");
    write_file(temp_dir / "assets" / "dir" / "a.txt");
    write_meta(temp_dir / "assets" / "dir" / "a.txt.meta", COOKED_UUID);
    REQUIRE(assets.rename("dir", "renamed").is_ok());
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "dir"));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "renamed" / "a.txt"));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "renamed" / "a.txt.meta"));
  }

  SUBCASE("rename that only changes the case") {
    write_file(temp_dir / "assets" / "a.txt");
    write_meta(temp_dir / "assets" / "a.txt.meta", COOKED_UUID);
    REQUIRE(assets.rename("a.txt", "A.txt").is_ok());
    auto r_list = fs->list_dir("project://assets");
    REQUIRE(r_list.is_ok());
    std::vector<std::string> names;
    for (const DirEntry& entry : r_list.value()) names.push_back(entry.name);
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<std::string>{"A.txt", "A.txt.meta"});
  }

  SUBCASE("rename onto a taken name fails and changes nothing") {
    write_file(temp_dir / "assets" / "a.txt");
    write_file(temp_dir / "assets" / "b.txt");
    CHECK_FALSE(assets.rename("a.txt", "b.txt").is_ok());
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
  }

  SUBCASE("rename onto a taken .meta moves the source back") {
    write_file(temp_dir / "assets" / "a.txt");
    write_meta(temp_dir / "assets" / "a.txt.meta", COOKED_UUID);
    write_meta(temp_dir / "assets" / "b.txt.meta", OTHER_UUID);
    CHECK_FALSE(assets.rename("a.txt", "b.txt").is_ok());
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt.meta"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "b.txt"));
  }

  SUBCASE("rename rejects bad names and paths") {
    write_file(temp_dir / "assets" / "a.txt");
    for (std::string_view name : {"", ".", "..", "sub/b.txt", "sub\\b.txt", "b:txt", "b?.txt", "b.txt.", "b.txt ", "b.txt.meta"}) {
      CAPTURE(name);
      CHECK_FALSE(assets.rename("a.txt", name).is_ok());
    }
    CHECK_FALSE(assets.rename("../a.txt", "b.txt").is_ok());
    CHECK_FALSE(assets.rename("", "b.txt").is_ok());
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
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
