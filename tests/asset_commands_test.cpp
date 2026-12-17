#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <doctest/doctest.h>

#include "editor/states/workspace/asset_tree.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/commands/delete_asset_command.hpp"
#include "editor/states/workspace/commands/rename_asset_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"

using namespace mole;

namespace {

constexpr std::string_view COOKED_UUID = "00000000-0000-0000-0000-00000000000a";

void write_file(const std::filesystem::path& path) {
  std::ofstream(path) << "x";
}

/** @brief A .meta listing one cooked asset. */
void write_meta(const std::filesystem::path& path, std::string_view uuid) {
  std::ofstream(path) << "{\"cooked_assets\": [{\"uuid\": \"" << uuid << "\", \"type\": 0}]}";
}

/** @brief A temp project (assets/ + cache/) with ProjectAssets wired like WorkspaceState does. */
struct Fixture {
  Fixture() {
    std::filesystem::remove_all(temp_dir);
    std::filesystem::create_directories(temp_dir / "assets");
    std::filesystem::create_directories(temp_dir / "cache");
    fs->mount("project", temp_dir);
    fs->mount("assets", temp_dir / "cache");
    resources_context.asset_manager = asset_manager.get();
    // After the asset manager is set: ProjectAssets copies the pointer when constructed
    assets = std::make_unique<ProjectAssets>(editor_context);
  }

  ~Fixture() {
    std::filesystem::remove_all(temp_dir);
  }

  [[nodiscard]] std::filesystem::path asset(std::string_view path) const {
    return temp_dir / "assets" / path;
  }

  [[nodiscard]] std::filesystem::path cooked() const {
    return temp_dir / "cache" / (std::string(COOKED_UUID) + ".asset");
  }

  /** @brief Entries in the trash folder, 0 if it doesn't exist. */
  [[nodiscard]] size_t trash_size() const {
    std::error_code error;
    auto it = std::filesystem::directory_iterator(temp_dir / "cache" / "trash", error);
    if (error) return 0;
    return static_cast<size_t>(std::distance(it, std::filesystem::directory_iterator{}));
  }

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_asset_commands_test";
  std::unique_ptr<IFileSystem> fs = std::move(IFileSystem::create()).value();
  Logger logger;
  OSContext os_context{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext resources_context{
    .os_context = &os_context
  };
  std::unique_ptr<AssetManager> asset_manager = std::move(AssetManager::create(resources_context)).value();
  EditorContext editor_context{
    .os_context = &os_context,
    .resources_context = &resources_context
  };
  std::unique_ptr<ProjectAssets> assets;
  CommandTimeline timeline;
};

} // anonymous

TEST_CASE("RenameAssetCommand: undo renames back with the .meta, redo renames again") {
  Fixture f;
  std::filesystem::create_directories(f.asset("sub"));
  write_file(f.asset("sub/a.txt"));
  write_meta(f.asset("sub/a.txt.meta"), COOKED_UUID);
  CommandHistory history(&f.timeline);

  REQUIRE(history.push(std::make_unique<RenameAssetCommand>(f.assets.get(), "sub/a.txt", "b.txt")).is_ok());
  CHECK(std::filesystem::exists(f.asset("sub/b.txt")));
  CHECK(std::filesystem::exists(f.asset("sub/b.txt.meta")));
  CHECK(f.assets->get_tree().find_file("sub/b.txt") != AssetTree::INVALID_INDEX);

  REQUIRE(history.undo().is_ok());
  CHECK(std::filesystem::exists(f.asset("sub/a.txt")));
  CHECK(std::filesystem::exists(f.asset("sub/a.txt.meta")));
  CHECK_FALSE(std::filesystem::exists(f.asset("sub/b.txt")));
  CHECK(f.assets->get_tree().find_file("sub/a.txt") != AssetTree::INVALID_INDEX);

  REQUIRE(history.redo().is_ok());
  CHECK(std::filesystem::exists(f.asset("sub/b.txt.meta")));
  CHECK_FALSE(std::filesystem::exists(f.asset("sub/a.txt")));
}

TEST_CASE("RenameAssetCommand: a failed rename is not recorded") {
  Fixture f;
  write_file(f.asset("a.txt"));
  write_file(f.asset("b.txt"));
  CommandHistory history(&f.timeline);

  CHECK_FALSE(history.push(std::make_unique<RenameAssetCommand>(f.assets.get(), "a.txt", "b.txt")).is_ok());
  CHECK_FALSE(history.can_undo());
}

TEST_CASE("DeleteAssetCommand: moves the file to the trash, undo brings it back with the same UUIDs") {
  Fixture f;
  write_file(f.asset("a.txt"));
  write_meta(f.asset("a.txt.meta"), COOKED_UUID);
  write_file(f.cooked());
  CommandHistory history(&f.timeline);
  REQUIRE(f.assets->rebuild_asset_tree().is_ok());

  REQUIRE(history.push(std::make_unique<DeleteAssetCommand>(f.assets.get(), "a.txt")).is_ok());
  CHECK_FALSE(std::filesystem::exists(f.asset("a.txt")));
  CHECK_FALSE(std::filesystem::exists(f.asset("a.txt.meta")));
  CHECK(f.assets->get_tree().find_file("a.txt") == AssetTree::INVALID_INDEX);
  // The cooked asset waits in the cache, so undo needs no re-cook
  CHECK(std::filesystem::exists(f.cooked()));
  CHECK(f.trash_size() == 2); // the file and its .meta

  REQUIRE(history.undo().is_ok());
  CHECK(std::filesystem::exists(f.asset("a.txt")));
  CHECK(std::filesystem::exists(f.asset("a.txt.meta")));
  CHECK(f.trash_size() == 0);
  auto r_uuid = f.assets->resolve("a.txt", static_cast<EAssetType>(0));
  REQUIRE(r_uuid.is_ok());
  CHECK(std::move(r_uuid).value().to_string() == COOKED_UUID);

  REQUIRE(history.redo().is_ok());
  CHECK_FALSE(std::filesystem::exists(f.asset("a.txt")));
  CHECK(f.trash_size() == 2);
}

TEST_CASE("DeleteAssetCommand: the trashed entry is purged when the command goes away while executed") {
  Fixture f;
  write_file(f.asset("a.txt"));
  write_meta(f.asset("a.txt.meta"), COOKED_UUID);
  write_file(f.cooked());

  SUBCASE("executed: deleted for good, with its cooked assets") {
    {
      CommandHistory history(&f.timeline);
      REQUIRE(history.push(std::make_unique<DeleteAssetCommand>(f.assets.get(), "a.txt")).is_ok());
    }
    CHECK(f.trash_size() == 0);
    CHECK_FALSE(std::filesystem::exists(f.cooked()));
    CHECK_FALSE(std::filesystem::exists(f.asset("a.txt")));
  }

  SUBCASE("undone: the restored file stays") {
    {
      CommandHistory history(&f.timeline);
      REQUIRE(history.push(std::make_unique<DeleteAssetCommand>(f.assets.get(), "a.txt")).is_ok());
      REQUIRE(history.undo().is_ok());
    }
    CHECK(std::filesystem::exists(f.asset("a.txt")));
    CHECK(std::filesystem::exists(f.asset("a.txt.meta")));
    CHECK(std::filesystem::exists(f.cooked()));
  }
}

TEST_CASE("DeleteAssetCommand: a folder goes to the trash and comes back whole") {
  Fixture f;
  std::filesystem::create_directories(f.asset("dir/nested"));
  write_file(f.asset("dir/nested/a.txt"));
  write_meta(f.asset("dir/nested/a.txt.meta"), COOKED_UUID);
  write_file(f.cooked());
  CommandHistory history(&f.timeline);

  REQUIRE(history.push(std::make_unique<DeleteAssetCommand>(f.assets.get(), "dir")).is_ok());
  CHECK_FALSE(std::filesystem::exists(f.asset("dir")));
  CHECK(f.trash_size() == 1);

  REQUIRE(history.undo().is_ok());
  CHECK(std::filesystem::exists(f.asset("dir/nested/a.txt")));
  CHECK(std::filesystem::exists(f.asset("dir/nested/a.txt.meta")));
  CHECK(std::filesystem::exists(f.cooked()));
}

TEST_CASE("DeleteAssetCommand: undo fails and keeps the entry in the trash if its path was taken meanwhile") {
  Fixture f;
  write_file(f.asset("a.txt"));
  CommandHistory history(&f.timeline);

  REQUIRE(history.push(std::make_unique<DeleteAssetCommand>(f.assets.get(), "a.txt")).is_ok());
  write_file(f.asset("a.txt"));
  CHECK_FALSE(history.undo().is_ok());
  CHECK(history.can_undo());
  CHECK(f.trash_size() == 1);
}

TEST_CASE("ProjectAssets: clear_trash deletes leftover trash and its cooked assets") {
  Fixture f;
  write_file(f.asset("a.txt"));
  write_meta(f.asset("a.txt.meta"), COOKED_UUID);
  write_file(f.cooked());

  REQUIRE(f.assets->clear_trash().is_ok()); // no trash yet is fine
  auto r_trash_path = f.assets->move_to_trash("a.txt");
  REQUIRE(r_trash_path.is_ok());
  REQUIRE(f.trash_size() == 2);

  REQUIRE(f.assets->clear_trash().is_ok());
  CHECK(f.trash_size() == 0);
  CHECK_FALSE(std::filesystem::exists(f.cooked()));
}
