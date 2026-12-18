#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "editor/editor_context.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/states/workspace/scene_document.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene_factory.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/uuid.hpp"

using namespace mole;

namespace {

/** @brief A temp project with one cooked scene ("level.scene", with its .meta) and a SceneFactory that can instantiate it. */
struct Fixture {
  Fixture() {
    std::filesystem::remove_all(temp_dir);
    std::filesystem::create_directories(temp_dir / "assets");
    std::filesystem::create_directories(temp_dir / "cache");
    fs->mount("project", temp_dir);
    fs->mount("assets", temp_dir / "cache");
    resources_context.asset_manager = asset_manager.get();
    resources_context.material_pool = material_pool.get();

    scene_factory = std::move(SceneFactory::create(node_system_context)).value();
    node_system_context.scene_factory = scene_factory.get();
    scene_factory->register_managers<EngineManagers>();
    REQUIRE(scene_factory->load_node_definitions_from(R"([{"name": "sprite_2d", "managers": ["transform_manager"]}])").is_ok());
    REQUIRE(scene_factory->load_scene_definitions_from(R"([{"name": "scene_2d", "managers": ["transform_manager"], "allowed_nodes": ["sprite_2d"]}])").is_ok());

    const std::string scene_text = nlohmann::json{
      {"scene_type", "scene_2d"},
      {"nodes", nlohmann::json::array()}
    }.dump();
    std::ofstream(asset("level.scene")) << scene_text;
    std::ofstream(asset("level.scene.meta")) << "{\"cooked_assets\": [{\"uuid\": \"" << scene_uuid.to_string() << "\", \"type\": " << static_cast<uint32_t>(EAssetType::Scene) << "}]}";

    AssetHeader header{
      .magic = {'M', 'O', 'L', 'E'},
      .version = ASSET_CURRENT_VERSION,
      .asset_type = EAssetType::Scene,
      .payload_size = static_cast<uint32_t>(scene_text.size())
    };
    std::ofstream cooked(temp_dir / "cache" / (scene_uuid.to_string() + ".asset"), std::ios::binary);
    cooked.write(reinterpret_cast<const char*>(&header), sizeof(header));
    cooked.write(scene_text.data(), static_cast<std::streamsize>(scene_text.size()));
    cooked.close();

    // After the asset manager is set: ProjectAssets copies the pointer when constructed
    assets = std::make_unique<ProjectAssets>(editor_context);
    REQUIRE(assets->rebuild_asset_tree().is_ok());
  }

  ~Fixture() {
    std::filesystem::remove_all(temp_dir);
  }

  [[nodiscard]] std::filesystem::path asset(std::string_view path) const {
    return temp_dir / "assets" / path;
  }

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_scene_document_test";
  UUID scene_uuid = UUID::generate_v4();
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
  std::unique_ptr<MaterialPool> material_pool = std::make_unique<MaterialPool>(resources_context);
  std::unique_ptr<ManagerReflectorBinderFactory<EngineManagers>> binder_factory = std::make_unique<ManagerReflectorBinderFactory<EngineManagers>>();
  NodeSystemContext node_system_context{
    .resources_context = &resources_context,
    .manager_reflector_binder_factory = binder_factory.get()
  };
  std::unique_ptr<SceneFactory> scene_factory;
  EditorContext editor_context{
    .node_system_context = &node_system_context,
    .os_context = &os_context,
    .resources_context = &resources_context
  };
  std::unique_ptr<ProjectAssets> assets;
};

} // anonymous

TEST_CASE("SceneDocument: save writes the scene back to its source file") {
  Fixture f;
  auto r_document = SceneDocument::create(f.editor_context, "level.scene", f.assets.get());
  REQUIRE(r_document.is_ok());
  auto document = std::move(r_document).value();

  std::filesystem::resize_file(f.asset("level.scene"), 0);
  REQUIRE(document->save().is_ok());

  nlohmann::json saved = nlohmann::json::parse(std::ifstream(f.asset("level.scene")));
  CHECK(saved["scene_type"] == "scene_2d");
}

TEST_CASE("SceneDocument: save refuses when the scene was renamed or deleted while open") {
  Fixture f;
  auto r_document = SceneDocument::create(f.editor_context, "level.scene", f.assets.get());
  REQUIRE(r_document.is_ok());
  auto document = std::move(r_document).value();

  // The tree is rebuilt after each change, like the asset commands do with refresh_asset_tree
  SUBCASE("renamed") {
    REQUIRE(f.assets->rename("level.scene", "other.scene").is_ok());
    REQUIRE(f.assets->rebuild_asset_tree().is_ok());
    CHECK_FALSE(document->save().is_ok());
    CHECK_FALSE(std::filesystem::exists(f.asset("level.scene")));
  }

  SUBCASE("deleted") {
    REQUIRE(f.assets->remove("level.scene").is_ok());
    REQUIRE(f.assets->rebuild_asset_tree().is_ok());
    CHECK_FALSE(document->save().is_ok());
    CHECK_FALSE(std::filesystem::exists(f.asset("level.scene")));
  }

  SUBCASE("another scene took the path") {
    REQUIRE(f.assets->rename("level.scene", "other.scene").is_ok());
    std::ofstream(f.asset("level.scene")) << "{}";
    std::ofstream(f.asset("level.scene.meta")) << "{\"cooked_assets\": [{\"uuid\": \"" << UUID::generate_v4().to_string() << "\", \"type\": " << static_cast<uint32_t>(EAssetType::Scene) << "}]}";
    REQUIRE(f.assets->rebuild_asset_tree().is_ok());

    CHECK_FALSE(document->save().is_ok());
    std::ifstream file(f.asset("level.scene"));
    CHECK(std::string(std::istreambuf_iterator<char>(file), {}) == "{}");
  }
}
