#include "editor/project.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "osal/ifile_system.hpp"
#include "utils/failure.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

constexpr const char* MANIFEST_FILE = "mole_project.json";
constexpr const char* NODE_DEFINITIONS_FILE = "node_definitions.json";
constexpr const char* SCENE_DEFINITIONS_FILE = "scene_definitions.json";
constexpr const char* ASSETS_DIR = "assets";
constexpr const char* CACHE_DIR = "cache";
constexpr const char* DEFAULT_SCENE_FILE = "scene.scene.json"; // copied into assets/ of a new project and set as its bootstrap scene

Failure fs_fail(std::string_view what, const std::filesystem::path& path, const std::error_code& ec, std::source_location loc = std::source_location::current()) {
  return mole::fail(std::format("{} {}: {}", what, path.string(), ec.message()), loc);
}

Result<void> require_file(const std::filesystem::path& path) {
  std::error_code ec;
  const bool exists = std::filesystem::is_regular_file(path, ec);
  if (ec) {
    return fs_fail("Failed to check file", path, ec);
  }
  if (!exists) {
    return mole::fail(std::format("Missing file {}", path.string()));
  }
  return mole::ok();
}

Result<void> write_file(const std::filesystem::path& path, std::string_view contents) {
  std::ofstream file(path, std::ios::binary);
  if (!file) {
    return mole::fail(std::format("Failed to open {} for writing", path.string()));
  }
  file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  if (!file) {
    return mole::fail(std::format("Failed to write {}", path.string()));
  }
  return mole::ok();
}

Result<std::string> read_string_field(const nlohmann::json& json, const char* key) {
  auto it = json.find(key);
  if (it == json.end() || !it->is_string()) {
    return mole::fail(std::format("Missing or non-string property '{}'", key));
  }
  return it->get<std::string>();
}

} // anonymous

Project::Project(std::string name, std::filesystem::path location, std::string bootstrap_scene) :
  name(std::move(name)),
  location(std::move(location)),
  bootstrap_scene(std::move(bootstrap_scene)) {}

Result<std::unique_ptr<Project>> Project::create(const ProjectOptions& options, IFileSystem* file_system) {
  const std::filesystem::path& location = options.location;
  std::error_code ec;
  const bool exists = std::filesystem::exists(location, ec);
  if (ec) {
    return fs_fail("Failed to check project location", location, ec);
  }

  // A missing location is fine: it is created together with assets/ below. An existing one must be an empty directory.
  if (exists) {
    const bool is_directory = std::filesystem::is_directory(location, ec);
    if (ec) {
      return fs_fail("Failed to check project location", location, ec);
    }
    if (!is_directory) {
      return mole::fail(std::format("Project location {} is not a directory", location.string()));
    }

    const bool is_empty = std::filesystem::is_empty(location, ec);
    if (ec) {
      return fs_fail("Failed to check project location", location, ec);
    }
    if (!is_empty) {
      return mole::fail(std::format("Project location {} is not empty", location.string()));
    }
  }

  // Read both sources before writing anything, so a broken engine install leaves the target directory untouched (or
  // not created at all).
  MOLE_TRY_ASSIGN(std::vector<uint8_t> node_definitions, file_system->read_bytes("editor://node_definitions.json"), "default node definitions");
  MOLE_TRY_ASSIGN(std::vector<uint8_t> scene_definitions, file_system->read_bytes("editor://scene_definitions.json"), "default scene definitions");
  MOLE_TRY_ASSIGN(std::vector<uint8_t> default_scene, file_system->read_bytes(std::format("editor://{}", DEFAULT_SCENE_FILE)), "default scene");

  const std::filesystem::path assets_path = location / ASSETS_DIR;
  const std::filesystem::path cache_path = location / CACHE_DIR;
  std::filesystem::create_directories(assets_path, ec);
  if (ec) {
    return fs_fail("Failed to create directory", assets_path, ec);
  }
  std::filesystem::create_directories(cache_path, ec);
  if (ec) {
    return fs_fail("Failed to create directory", cache_path, ec);
  }

  const std::string_view node_definitions_text(reinterpret_cast<const char*>(node_definitions.data()), node_definitions.size());
  const std::string_view scene_definitions_text(reinterpret_cast<const char*>(scene_definitions.data()), scene_definitions.size());
  MOLE_TRY(write_file(location / NODE_DEFINITIONS_FILE, node_definitions_text), "{}", NODE_DEFINITIONS_FILE);
  MOLE_TRY(write_file(location / SCENE_DEFINITIONS_FILE, scene_definitions_text), "{}", SCENE_DEFINITIONS_FILE);

  // Only the source file is written: its .meta and cooked asset are made by the asset sync when the workspace opens.
  const std::string_view default_scene_text(reinterpret_cast<const char*>(default_scene.data()), default_scene.size());
  MOLE_TRY(write_file(assets_path / DEFAULT_SCENE_FILE, default_scene_text), "{}", DEFAULT_SCENE_FILE);

  nlohmann::json manifest = nlohmann::json::object();
  manifest["name"] = options.name;
  manifest["bootstrap_scene"] = DEFAULT_SCENE_FILE;
  MOLE_TRY(write_file(location / MANIFEST_FILE, manifest.dump(2, ' ', false, nlohmann::json::error_handler_t::replace)));

  return std::unique_ptr<Project>(new Project(options.name, location, DEFAULT_SCENE_FILE));
}

Result<std::unique_ptr<Project>> Project::load(std::filesystem::path location) {
  const std::filesystem::path manifest_path = location / MANIFEST_FILE;
  MOLE_TRY(require_file(manifest_path));
  MOLE_TRY(require_file(location / NODE_DEFINITIONS_FILE));
  MOLE_TRY(require_file(location / SCENE_DEFINITIONS_FILE));

  std::ifstream file(manifest_path, std::ios::binary);
  if (!file) {
    return mole::fail(std::format("Failed to open {}", manifest_path.string()));
  }

  nlohmann::json manifest = nlohmann::json::parse(file, nullptr, false);
  if (manifest.is_discarded() || !manifest.is_object()) {
    return mole::fail(std::format("{} is not a JSON object", manifest_path.string()));
  }

  MOLE_TRY_ASSIGN(std::string name, read_string_field(manifest, "name"), "{}", manifest_path.string());
  MOLE_TRY_ASSIGN(std::string bootstrap_scene, read_string_field(manifest, "bootstrap_scene"), "{}", manifest_path.string());

  return std::unique_ptr<Project>(new Project(std::move(name), std::move(location), std::move(bootstrap_scene)));
}

const std::string& Project::get_bootstrap_scene_asset_path() const {
  return bootstrap_scene;
}

std::string_view Project::get_name() const { return name; }

const std::filesystem::path& Project::get_location() const { return location; }

} // mole
