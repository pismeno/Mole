#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "node_system/engine_managers.hpp"
#include "node_system/managers/camera_manager.hpp"
#include "node_system/managers/transform_manager.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "node_system/scene_factory.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

using namespace mole;

TEST_CASE("Scene: destroyed node is invalid and its UUID is released") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  UUID uuid = UUID::generate_v4();
  NodeID node = scene.create_node(NodeID::INVALID, "node", uuid);
  REQUIRE(scene.is_node_valid(node));
  CHECK(scene.get_node_by_uuid(uuid) == node);

  scene.destroy_node(node);

  CHECK_FALSE(scene.is_node_valid(node));
  CHECK(scene.get_node_by_uuid(uuid) == NodeID::INVALID);
  CHECK_FALSE(scene.get_uuid(node).is_ok());
}

TEST_CASE("Scene: destroying a parent destroys its children") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  NodeID parent = scene.create_node(NodeID::INVALID, "node");
  NodeID child = scene.create_node(parent, "node");
  REQUIRE(scene.get_nodes_parent(child) == parent);
  REQUIRE(scene.get_nodes_children(parent).size() == 1);

  scene.destroy_node(parent);

  CHECK_FALSE(scene.is_node_valid(parent));
  CHECK_FALSE(scene.is_node_valid(child));
}

TEST_CASE("Scene: clear_nodes invalidates old IDs even after slot reuse") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  UUID uuid = UUID::generate_v4();
  NodeID old_node = scene.create_node(NodeID::INVALID, "node", uuid);
  REQUIRE(scene.is_node_valid(old_node));

  scene.clear_nodes();
  CHECK_FALSE(scene.is_node_valid(old_node));
  CHECK(scene.get_node_by_uuid(uuid) == NodeID::INVALID);

  NodeID new_node = scene.create_node(NodeID::INVALID, "node", uuid);
  REQUIRE(scene.is_node_valid(new_node));
  CHECK(new_node.index() == old_node.index());
  CHECK_FALSE(scene.is_node_valid(old_node));
}

TEST_CASE("SceneFactory: save_scene") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_scene_save_test";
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
  res_ctx.asset_manager = mgr.get();

  MaterialPool pool(res_ctx);
  res_ctx.material_pool = &pool;

  auto binder_factory = std::make_unique<ManagerReflectorBinderFactory<EngineManagers>>();
  NodeSystemContext node_ctx{
    .resources_context = &res_ctx,
    .manager_reflector_binder_factory = binder_factory.get()
  };

  auto r_sf = SceneFactory::create(node_ctx);
  REQUIRE(r_sf.is_ok());
  auto sf = std::move(r_sf).value();

  REQUIRE(sf->load_node_definitions_from(R"([{ "name": "empty", "managers": [] }])").is_ok());
  REQUIRE(sf->load_scene_definitions_from(R"([{ "name": "empty_scene", "managers": [], "allowed_nodes": ["empty"] }])").is_ok());

  auto r_scene = sf->create_scene("empty_scene");
  REQUIRE(r_scene.is_ok());
  auto scene = std::move(r_scene).value();

  SUBCASE("skips destroyed nodes") {
    UUID kept_uuid = UUID::generate_v4();
    NodeID dead = scene->create_node(NodeID::INVALID, "empty");
    NodeID kept = scene->create_node(NodeID::INVALID, "empty", kept_uuid);
    REQUIRE(scene->is_node_valid(kept));
    scene->destroy_node(dead);

    nlohmann::json json;
    JsonWriteReflector writer(json);
    REQUIRE(sf->save_scene(writer, *scene).is_ok());

    REQUIRE(json["nodes"].size() == 1);
    CHECK(json["nodes"][0]["id"] == kept_uuid.to_string());
  }

  SUBCASE("keeps parents before children and the sibling order across a load round trip") {
    UUID root_uuid = UUID::generate_v4();
    UUID a_uuid = UUID::generate_v4();
    UUID b_uuid = UUID::generate_v4();
    NodeID root = scene->create_node(NodeID::INVALID, "empty", root_uuid);
    NodeID a = scene->create_node(root, "empty", a_uuid);
    NodeID b = scene->create_node(root, "empty", b_uuid);

    // Moving A out and back puts it after B, which no longer matches the slot order (A's slot is lower)
    REQUIRE(scene->reparent_node(a, NodeID::INVALID).is_ok());
    REQUIRE(scene->reparent_node(a, root).is_ok());
    REQUIRE(scene->get_nodes_children(root) == std::vector<NodeID>{b, a});

    nlohmann::json json;
    JsonWriteReflector writer(json);
    REQUIRE(sf->save_scene(writer, *scene).is_ok());

    REQUIRE(json["nodes"].size() == 3);
    CHECK(json["nodes"][0]["id"] == root_uuid.to_string());
    CHECK(json["nodes"][1]["id"] == b_uuid.to_string());
    CHECK(json["nodes"][2]["id"] == a_uuid.to_string());

    JsonReadReflector reader(json);
    auto r_loaded = sf->load_scene(reader);
    REQUIRE(r_loaded.is_ok());
    auto loaded = std::move(r_loaded).value();

    NodeID loaded_root = loaded->get_node_by_uuid(root_uuid);
    REQUIRE(loaded->is_node_valid(loaded_root));
    CHECK(loaded->get_nodes_children(loaded_root) == std::vector<NodeID>{loaded->get_node_by_uuid(b_uuid), loaded->get_node_by_uuid(a_uuid)});
  }

  std::filesystem::remove_all(temp_dir);
}

TEST_CASE("Scene: get_root_nodes, get_node_type and get_node_managers") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);

  NodeID root_a = scene.create_node(NodeID::INVALID, "spatial");
  NodeID root_b = scene.create_node(NodeID::INVALID, "unknown");
  NodeID child = scene.create_node(root_a, "spatial");

  std::vector<NodeID> roots = scene.get_root_nodes();
  REQUIRE(roots.size() == 2);
  CHECK(roots[0] == root_a);
  CHECK(roots[1] == root_b);

  CHECK(scene.get_node_type(child) == "spatial");
  CHECK(scene.get_node_type(NodeID::INVALID).empty());

  auto child_managers = scene.get_node_managers(child);
  REQUIRE(child_managers.size() == 1);
  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  CHECK(child_managers[0] == &r_transforms.value().get());
  CHECK(scene.get_node_managers(root_b).empty());
}

TEST_CASE("Scene: get_node_types lists every registered node type once") {
  Logger logger;
  Scene scene(&logger, "test_scene");

  CHECK(scene.get_node_types().empty());

  scene.add_manager(std::make_unique<TransformManager>());
  const std::string spatial_managers[] = {TransformManager::TYPE_ID};
  const std::string missing_managers[] = {"missing_manager"};
  scene.add_node_type("spatial", spatial_managers);
  scene.add_node_type("empty", {});
  scene.add_node_type("spatial", {});
  scene.add_node_type("broken", missing_managers);
  (void)scene.create_node(NodeID::INVALID, "unregistered");

  std::vector<std::string_view> types = scene.get_node_types();
  std::ranges::sort(types);
  CHECK(types == std::vector<std::string_view>{"empty", "spatial"});
}

TEST_CASE("Scene: reparent_node moves subtrees, detaches to the root and rejects cycles") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  NodeID a = scene.create_node(NodeID::INVALID, "node");
  NodeID b = scene.create_node(a, "node");
  NodeID c = scene.create_node(b, "node");
  NodeID other = scene.create_node(NodeID::INVALID, "node");

  CHECK(scene.is_ancestor_of(a, c));
  CHECK(scene.is_ancestor_of(b, c));
  CHECK_FALSE(scene.is_ancestor_of(c, a));
  CHECK_FALSE(scene.is_ancestor_of(c, c));
  CHECK_FALSE(scene.is_ancestor_of(NodeID::INVALID, c));

  SUBCASE("moving a subtree under another parent") {
    REQUIRE(scene.reparent_node(b, other).is_ok());
    CHECK(scene.get_nodes_parent(b) == other);
    CHECK(scene.get_nodes_parent(c) == b);
    CHECK(scene.get_nodes_children(a).empty());
    CHECK(scene.get_nodes_children(other) == std::vector<NodeID>{b});
  }

  SUBCASE("detaching to the root") {
    REQUIRE(scene.reparent_node(b, NodeID::INVALID).is_ok());
    CHECK(scene.get_nodes_parent(b) == NodeID::INVALID);
    CHECK(scene.get_nodes_children(a).empty());
    CHECK(scene.get_root_nodes().size() == 3);
  }

  SUBCASE("cycles and self-parenting are rejected without changes") {
    CHECK_FALSE(scene.reparent_node(a, c).is_ok());
    CHECK_FALSE(scene.reparent_node(a, b).is_ok());
    CHECK_FALSE(scene.reparent_node(b, b).is_ok());
    CHECK(scene.get_nodes_parent(a) == NodeID::INVALID);
    CHECK(scene.get_nodes_parent(b) == a);
    CHECK(scene.get_nodes_parent(c) == b);
  }

  SUBCASE("reparenting to the current parent keeps the sibling order") {
    NodeID b2 = scene.create_node(a, "node");
    REQUIRE(scene.reparent_node(b, a).is_ok());
    CHECK(scene.get_nodes_children(a) == std::vector<NodeID>{b, b2});
  }
}

TEST_CASE("Scene: a node detached to the root stops inheriting its old parent's transform") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);
  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  TransformManager& transforms = std::move(r_transforms).value();

  NodeID parent = scene.create_node(NodeID::INVALID, "spatial");
  NodeID child = scene.create_node(parent, "spatial");
  REQUIRE(transforms.set_node_position(parent, glm::vec2(10.0f, 0.0f)).is_ok());
  scene.update();
  REQUIRE(transforms.get_global_matrix(child)[2][0] == doctest::Approx(10.0f));

  REQUIRE(scene.reparent_node(child, NodeID::INVALID).is_ok());
  scene.update();
  CHECK(transforms.get_global_matrix(child)[2][0] == doctest::Approx(0.0f));
}

TEST_CASE("TransformManager: applying edited JSON through the binder updates the global matrix") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);

  NodeID node = scene.create_node(NodeID::INVALID, "spatial");
  scene.update();
  scene.end_frame();
  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  TransformManager& transforms = std::move(r_transforms).value();

  auto write_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonWriteReflector>();
  auto read_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonReadReflector>();

  nlohmann::json json;
  JsonWriteReflector writer(json);
  write_binder->get_entry(TransformManager::TYPE_ID)->reflect(&transforms, node, writer, scene);
  json["position"]["x"] = 5.0f;
  json["position"]["y"] = -3.0f;

  JsonReadReflector reader(json);
  read_binder->get_entry(TransformManager::TYPE_ID)->reflect(&transforms, node, reader, scene);
  scene.update();

  const glm::mat3& mat = transforms.get_global_matrix(node);
  CHECK(mat[2][0] == doctest::Approx(5.0f));
  CHECK(mat[2][1] == doctest::Approx(-3.0f));
}

TEST_CASE("Scene: get_manager fails for a manager the scene type doesn't have") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);
  NodeID node = scene.create_node(NodeID::INVALID, "spatial");

  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  auto node_managers = scene.get_node_managers(node);
  REQUIRE(node_managers.size() == 1);
  CHECK(node_managers[0] == &r_transforms.value().get());

  auto r_camera = scene.get_manager<CameraManager>();
  REQUIRE_FALSE(r_camera.is_ok());
  CHECK(r_camera.error().find("camera_manager") != std::string::npos);
  CHECK(r_camera.error().find("test_scene") != std::string::npos);

  auto r_by_name = scene.get_manager_by_name("camera_manager");
  REQUIRE_FALSE(r_by_name.is_ok());
  CHECK(r_by_name.error().find("camera_manager") != std::string::npos);
  CHECK(r_by_name.error().find("test_scene") != std::string::npos);

  const Scene& const_scene = scene;
  auto r_const_transforms = const_scene.get_manager<TransformManager>();
  REQUIRE(r_const_transforms.is_ok());
  CHECK(&r_const_transforms.value().get() == &r_transforms.value().get());
}
