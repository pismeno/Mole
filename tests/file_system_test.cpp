#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <doctest/doctest.h>

#include "osal/ifile_system.hpp"

using namespace mole;

TEST_CASE("WindowsFileSystem: exists, is_file, and is_dir") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_fs_test";
  std::filesystem::create_directories(temp_dir);

  std::filesystem::path test_file = temp_dir / "test_file.txt";
  std::filesystem::path test_subdir = temp_dir / "subdir";
  std::filesystem::create_directories(test_subdir);

  {
    std::ofstream ofs(test_file);
    ofs << "hello mole";
  }

  fs->mount("test", temp_dir);

  SUBCASE("exists checks") {
    auto r_file_exists = fs->exists("test://test_file.txt");
    REQUIRE(r_file_exists.is_ok());
    CHECK(r_file_exists.value() == true);

    auto r_dir_exists = fs->exists("test://subdir");
    REQUIRE(r_dir_exists.is_ok());
    CHECK(r_dir_exists.value() == true);

    auto r_missing_exists = fs->exists("test://nonexistent.txt");
    REQUIRE(r_missing_exists.is_ok());
    CHECK(r_missing_exists.value() == false);

    auto r_invalid_prefix = fs->exists("unmounted://test_file.txt");
    CHECK_FALSE(r_invalid_prefix.is_ok());
  }

  SUBCASE("is_file checks") {
    auto r_is_file = fs->is_file("test://test_file.txt");
    REQUIRE(r_is_file.is_ok());
    CHECK(r_is_file.value() == true);

    auto r_dir_is_file = fs->is_file("test://subdir");
    REQUIRE(r_dir_is_file.is_ok());
    CHECK(r_dir_is_file.value() == false);

    auto r_missing_is_file = fs->is_file("test://nonexistent.txt");
    REQUIRE(r_missing_is_file.is_ok());
    CHECK(r_missing_is_file.value() == false);

    auto r_invalid_prefix = fs->is_file("unmounted://test_file.txt");
    CHECK_FALSE(r_invalid_prefix.is_ok());
  }

  SUBCASE("is_dir checks") {
    auto r_dir_is_dir = fs->is_dir("test://subdir");
    REQUIRE(r_dir_is_dir.is_ok());
    CHECK(r_dir_is_dir.value() == true);

    auto r_file_is_dir = fs->is_dir("test://test_file.txt");
    REQUIRE(r_file_is_dir.is_ok());
    CHECK(r_file_is_dir.value() == false);

    auto r_missing_is_dir = fs->is_dir("test://nonexistent_dir");
    REQUIRE(r_missing_is_dir.is_ok());
    CHECK(r_missing_is_dir.value() == false);

    auto r_invalid_prefix = fs->is_dir("unmounted://subdir");
    CHECK_FALSE(r_invalid_prefix.is_ok());
  }

  SUBCASE("make_file checks") {
    auto r_make = fs->make_file("test://created_file.txt");
    REQUIRE(r_make.is_ok());

    auto r_exists = fs->exists("test://created_file.txt");
    REQUIRE(r_exists.is_ok());
    CHECK(r_exists.value() == true);

    auto r_is_f = fs->is_file("test://created_file.txt");
    REQUIRE(r_is_f.is_ok());
    CHECK(r_is_f.value() == true);

    auto r_invalid_prefix = fs->make_file("unmounted://created_file.txt");
    CHECK_FALSE(r_invalid_prefix.is_ok());
  }

  SUBCASE("remove checks") {
    // Remove existing file
    auto r_rem_file = fs->remove("test://test_file.txt");
    REQUIRE(r_rem_file.is_ok());

    auto r_exists = fs->exists("test://test_file.txt");
    REQUIRE(r_exists.is_ok());
    CHECK(r_exists.value() == false);
  }

  SUBCASE("exe:// default mount and get_executable_dir checks") {
    std::filesystem::path exe_dir = fs->get_executable_dir();
    CHECK_FALSE(exe_dir.empty());

    auto resolved_exe = fs->resolve("exe://");
    REQUIRE(resolved_exe.is_ok());
    CHECK(resolved_exe.value() == exe_dir);

    std::filesystem::path sub_dir = exe_dir / "test_subdir";
    std::filesystem::create_directories(sub_dir);
    fs->mount("sub", sub_dir);

    auto r_mount_virt = fs->mount_from_virtual("virt_test", "sub://");
    REQUIRE(r_mount_virt.is_ok());

    auto resolved_virt = fs->resolve("virt_test://test_file.txt");
    REQUIRE(resolved_virt.is_ok());
    CHECK(resolved_virt.value() == sub_dir / "test_file.txt");

    std::filesystem::remove_all(sub_dir);
  }

  // Remove existing directory
  auto r_rem_dir = fs->remove("test://subdir");
  REQUIRE(r_rem_dir.is_ok());

  auto r_dir_exists = fs->exists("test://subdir");
  REQUIRE(r_dir_exists.is_ok());
  CHECK(r_dir_exists.value() == false);

  // Remove non-existent path
  auto r_rem_missing = fs->remove("test://nonexistent_path");
  CHECK_FALSE(r_rem_missing.is_ok());

  // Remove with invalid prefix
  auto r_invalid_prefix = fs->remove("unmounted://some_file.txt");
  CHECK_FALSE(r_invalid_prefix.is_ok());

  // Cleanup
  std::error_code ec;
  std::filesystem::remove_all(temp_dir, ec);
}

TEST_CASE("WindowsFileSystem: unresolvable path keeps resolve() origin") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  auto r_bytes = fs->read_bytes("nomount://x");
  REQUIRE_FALSE(r_bytes.is_ok());
  CHECK(r_bytes.error() == "No mount point for prefix: nomount");
  REQUIRE(r_bytes.failure().trace().size() >= 2);
  CHECK(r_bytes.failure().trace().back().context == "nomount://x");
}

TEST_CASE("WindowsFileSystem: list_dir") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::error_code ec;
  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_fs_list_dir_test";
  std::filesystem::remove_all(temp_dir, ec);
  std::filesystem::create_directories(temp_dir / "sub");
  std::filesystem::create_directories(temp_dir / "empty");
  {
    std::ofstream ofs(temp_dir / "a.txt", std::ios::binary);
    ofs << "12345";
  }
  {
    std::ofstream ofs(temp_dir / "sub" / "nested.txt");
    ofs << "nested";
  }

  fs->mount("listdir", temp_dir);

  SUBCASE("root listing") {
    auto r_list = fs->list_dir("listdir://");
    REQUIRE(r_list.is_ok());
    std::vector<DirEntry> entries = std::move(r_list).value();
    REQUIRE(entries.size() == 3);

    std::set<std::string> names;
    for (const DirEntry& entry : entries) {
      names.insert(entry.name);
      if (entry.name == "a.txt") {
        CHECK(entry.type == EDirEntryType::FILE);
        CHECK(entry.size == 5);
        CHECK(entry.last_write_time != 0);
      } else {
        CHECK(entry.type == EDirEntryType::DIRECTORY);
      }
    }
    CHECK(names == std::set<std::string>{"a.txt", "sub", "empty"});
  }

  SUBCASE("subdirectory") {
    auto r_list = fs->list_dir("listdir://sub");
    REQUIRE(r_list.is_ok());
    std::vector<DirEntry> entries = std::move(r_list).value();
    REQUIRE(entries.size() == 1);
    CHECK(entries[0].name == "nested.txt");
    CHECK(entries[0].type == EDirEntryType::FILE);
  }

  SUBCASE("empty directory") {
    auto r_list = fs->list_dir("listdir://empty");
    REQUIRE(r_list.is_ok());
    CHECK(r_list.value().empty());
  }

  SUBCASE("errors") {
    CHECK_FALSE(fs->list_dir("listdir://a.txt").is_ok());
    CHECK_FALSE(fs->list_dir("listdir://missing").is_ok());
    CHECK_FALSE(fs->list_dir("unmounted://x").is_ok());
  }

  std::filesystem::remove_all(temp_dir, ec);
}

TEST_CASE("WindowsFileSystem: Win32 failures carry the error code") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::error_code ec;
  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_fs_win32_error_test";
  std::filesystem::path locked_file = temp_dir / "locked.txt";
  constexpr std::filesystem::perms write_perms = std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write;
  // A previous run that aborted mid-subcase may have left the file read-only, which would make remove_all fail
  std::filesystem::permissions(locked_file, write_perms, std::filesystem::perm_options::add, ec);
  std::filesystem::remove_all(temp_dir, ec);
  std::filesystem::create_directories(temp_dir);
  {
    std::ofstream ofs(locked_file, std::ios::binary);
    ofs << "locked";
  }

  fs->mount("w32err", temp_dir);

  SUBCASE("sharing violation") {
    std::ifstream reader(locked_file, std::ios::binary);
    REQUIRE(reader.is_open());

    auto r_write = fs->write_bytes("w32err://locked.txt", {1, 2, 3});
    REQUIRE_FALSE(r_write.is_ok());
    CHECK(r_write.error().find("Win32 error 32 (") != std::string::npos);
    CHECK(r_write.error().find("Failed to open file for writing") != std::string::npos);
    REQUIRE_FALSE(r_write.failure().trace().empty());
    CHECK(std::string_view(r_write.failure().trace()[0].file).ends_with("windows_file_system.cpp"));
  }

  SUBCASE("read-only file") {
    // MSVC STL sets FILE_ATTRIBUTE_READONLY only once every write bit is cleared, so owner_write alone isn't enough
    std::filesystem::permissions(locked_file, write_perms, std::filesystem::perm_options::remove);

    auto r_write = fs->write_bytes("w32err://locked.txt", {1, 2, 3});
    CHECK_FALSE(r_write.is_ok());
    if (!r_write.is_ok()) {
      CHECK(r_write.error().find("Win32 error 5 (") != std::string::npos);
    }
  }

  SUBCASE("missing file") {
    auto r_read = fs->read_bytes("w32err://missing.txt");
    REQUIRE_FALSE(r_read.is_ok());
    CHECK(r_read.error().find("Win32 error 2 (") != std::string::npos);
  }

  std::filesystem::permissions(locked_file, write_perms, std::filesystem::perm_options::add, ec);
  std::filesystem::remove_all(temp_dir, ec);
}
