#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/commands/create_node_command.hpp"
#include "editor/states/workspace/commands/destroy_node_command.hpp"
#include "editor/states/workspace/commands/rename_node_command.hpp"
#include "editor/states/workspace/commands/reparent_node_command.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/managers/transform_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "osal/logger.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

using namespace mole;

namespace {

UUID uuid_of(const Scene& scene, NodeID node_id) {
  auto r_uuid = scene.get_uuid(node_id);
  REQUIRE(r_uuid.is_ok());
  return std::move(r_uuid).value();
}

glm::vec2 global_position(const Scene& scene, UUID uuid) {
  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  const TransformManager& transforms = std::move(r_transforms).value();
  const glm::mat3& mat = transforms.get_global_matrix(scene.get_node_by_uuid(uuid));
  return {mat[2][0], mat[2][1]};
}

} // anonymous

TEST_CASE("DestroyNodeCommand: undo restores the subtree with UUIDs, hierarchy and manager data, redo destroys it again") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);
  auto r_transforms = scene.get_manager<TransformManager>();
  REQUIRE(r_transforms.is_ok());
  TransformManager& transforms = std::move(r_transforms).value();

  auto read_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonReadReflector>();
  auto write_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonWriteReflector>();

  // root -> middle -> (leaf_a, leaf_b)
  NodeID root = scene.create_node(NodeID::INVALID, "spatial");
  NodeID middle = scene.create_node(root, "spatial");
  NodeID leaf_a = scene.create_node(middle, "spatial");
  NodeID leaf_b = scene.create_node(middle, "spatial");
  REQUIRE(transforms.set_node_position(root, glm::vec2(1.0f, 2.0f)).is_ok());
  REQUIRE(transforms.set_node_position(middle, glm::vec2(3.0f, 4.0f)).is_ok());
  REQUIRE(transforms.set_node_position(leaf_b, glm::vec2(10.0f, 0.0f)).is_ok());
  scene.update();

  const UUID root_uuid = uuid_of(scene, root);
  const UUID middle_uuid = uuid_of(scene, middle);
  const UUID leaf_a_uuid = uuid_of(scene, leaf_a);
  const UUID leaf_b_uuid = uuid_of(scene, leaf_b);

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<DestroyNodeCommand>(&scene, read_binder.get(), write_binder.get(), middle_uuid)).is_ok());

  CHECK(scene.get_node_by_uuid(middle_uuid) == NodeID::INVALID);
  CHECK(scene.get_node_by_uuid(leaf_a_uuid) == NodeID::INVALID);
  CHECK(scene.get_node_by_uuid(leaf_b_uuid) == NodeID::INVALID);
  CHECK(scene.get_nodes_children(root).empty());

  REQUIRE(history.undo().is_ok());
  scene.update();

  NodeID restored_middle = scene.get_node_by_uuid(middle_uuid);
  REQUIRE(restored_middle.is_valid());
  CHECK(scene.get_nodes_parent(restored_middle) == scene.get_node_by_uuid(root_uuid));
  CHECK(scene.get_node_type(restored_middle) == "spatial");

  std::vector<NodeID> restored_children = scene.get_nodes_children(restored_middle);
  REQUIRE(restored_children.size() == 2);
  CHECK(restored_children[0] == scene.get_node_by_uuid(leaf_a_uuid)); // original child order
  CHECK(restored_children[1] == scene.get_node_by_uuid(leaf_b_uuid));

  CHECK(global_position(scene, middle_uuid).x == doctest::Approx(4.0f));
  CHECK(global_position(scene, middle_uuid).y == doctest::Approx(6.0f));
  CHECK(global_position(scene, leaf_b_uuid).x == doctest::Approx(14.0f));
  CHECK(global_position(scene, leaf_b_uuid).y == doctest::Approx(6.0f));

  REQUIRE(history.redo().is_ok());
  CHECK(scene.get_node_by_uuid(middle_uuid) == NodeID::INVALID);
  CHECK(scene.get_node_by_uuid(leaf_b_uuid) == NodeID::INVALID);
}

TEST_CASE("DestroyNodeCommand: a root node is restored at the root") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  auto read_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonReadReflector>();
  auto write_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonWriteReflector>();

  NodeID node = scene.create_node(NodeID::INVALID, "node");
  const UUID uuid = uuid_of(scene, node);

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<DestroyNodeCommand>(&scene, read_binder.get(), write_binder.get(), uuid)).is_ok());
  REQUIRE(history.undo().is_ok());

  NodeID restored = scene.get_node_by_uuid(uuid);
  REQUIRE(restored.is_valid());
  CHECK(scene.get_nodes_parent(restored) == NodeID::INVALID);
}

TEST_CASE("ReparentNodeCommand: undo and redo move the node between parents and the root") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  NodeID parent = scene.create_node(NodeID::INVALID, "node");
  NodeID child = scene.create_node(parent, "node");
  const UUID parent_uuid = uuid_of(scene, parent);
  const UUID child_uuid = uuid_of(scene, child);

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<ReparentNodeCommand>(&scene, child_uuid, parent_uuid, UUID{})).is_ok());
  CHECK(scene.get_nodes_parent(child) == NodeID::INVALID);

  REQUIRE(history.undo().is_ok());
  CHECK(scene.get_nodes_parent(child) == parent);

  REQUIRE(history.redo().is_ok());
  CHECK(scene.get_nodes_parent(child) == NodeID::INVALID);
}

TEST_CASE("CreateNodeCommand: creates under the parent with the given UUID, undo removes it, redo recreates the same UUID") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  NodeID parent = scene.create_node(NodeID::INVALID, "node");
  const UUID parent_uuid = uuid_of(scene, parent);
  const UUID node_uuid = UUID::generate_v4();

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<CreateNodeCommand>(&scene, node_uuid, parent_uuid, "node")).is_ok());
  NodeID created = scene.get_node_by_uuid(node_uuid);
  REQUIRE(created.is_valid());
  CHECK(scene.get_nodes_parent(created) == parent);
  CHECK(scene.get_node_type(created) == "node");

  REQUIRE(history.undo().is_ok());
  CHECK(scene.get_node_by_uuid(node_uuid) == NodeID::INVALID);
  CHECK(scene.get_nodes_children(parent).empty());

  REQUIRE(history.redo().is_ok());
  NodeID recreated = scene.get_node_by_uuid(node_uuid);
  REQUIRE(recreated.is_valid());
  CHECK(scene.get_nodes_parent(recreated) == parent);
}

TEST_CASE("CreateNodeCommand: a nil parent creates a root node") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  const UUID node_uuid = UUID::generate_v4();

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<CreateNodeCommand>(&scene, node_uuid, UUID{}, "node")).is_ok());
  NodeID created = scene.get_node_by_uuid(node_uuid);
  REQUIRE(created.is_valid());
  CHECK(scene.get_nodes_parent(created) == NodeID::INVALID);
}

TEST_CASE("CreateNodeCommand: execute fails without being recorded") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  NodeID existing = scene.create_node(NodeID::INVALID, "node");
  const UUID existing_uuid = uuid_of(scene, existing);
  CommandTimeline timeline;
  CommandHistory history{&timeline};

  SUBCASE("missing parent") {
    const UUID node_uuid = UUID::generate_v4();
    CHECK(!history.push(std::make_unique<CreateNodeCommand>(&scene, node_uuid, UUID::generate_v4(), "node")).is_ok());
    CHECK(scene.get_node_by_uuid(node_uuid) == NodeID::INVALID);
  }

  SUBCASE("UUID already in use") {
    CHECK(!history.push(std::make_unique<CreateNodeCommand>(&scene, existing_uuid, UUID{}, "node")).is_ok());
  }

  // Nothing was recorded, so undo is a no-op and the existing node survives
  REQUIRE(history.undo().is_ok());
  CHECK(scene.get_node_by_uuid(existing_uuid) == existing);
  CHECK(scene.get_root_nodes().size() == 1);
}

TEST_CASE("CreateNodeCommand: undo fails when the node has children and leaves them alive") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  const UUID node_uuid = UUID::generate_v4();

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<CreateNodeCommand>(&scene, node_uuid, UUID{}, "node")).is_ok());
  NodeID created = scene.get_node_by_uuid(node_uuid);
  NodeID child = scene.create_node(created, "node"); // outside the history, so the history is out of sync

  CHECK(!history.undo().is_ok());
  CHECK(scene.is_node_valid(created));
  CHECK(scene.is_node_valid(child));
  CHECK(scene.get_nodes_parent(child) == created);
}

TEST_CASE("RenameNodeCommand: undo and redo switch between the old and new name") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<NameManager>());
  const std::string managers[] = {NameManager::TYPE_ID};
  scene.add_node_type("named", managers);
  NodeID node = scene.create_node(NodeID::INVALID, "named");
  const UUID node_uuid = uuid_of(scene, node);
  auto r_names = scene.get_manager<NameManager>();
  REQUIRE(r_names.is_ok());
  NameManager& names = std::move(r_names).value();
  REQUIRE(names.get_name(node).value() == "New Node");

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  REQUIRE(history.push(std::make_unique<RenameNodeCommand>(&scene, node_uuid, "New Node", "Player")).is_ok());
  CHECK(names.get_name(node).value() == "Player");
  CHECK(names.get_nodes("Player") == std::vector<NodeID>{node});

  REQUIRE(history.undo().is_ok());
  CHECK(names.get_name(node).value() == "New Node");
  CHECK(names.get_nodes("Player").empty());

  REQUIRE(history.redo().is_ok());
  CHECK(names.get_name(node).value() == "Player");
}

TEST_CASE("RenameNodeCommand: fails for a node without a name or that no longer exists") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  scene.add_manager(std::make_unique<NameManager>());
  NodeID unnamed = scene.create_node(NodeID::INVALID, "node");

  CommandTimeline timeline;
  CommandHistory history{&timeline};
  CHECK_FALSE(history.push(std::make_unique<RenameNodeCommand>(&scene, uuid_of(scene, unnamed), "", "Player")).is_ok());
  CHECK_FALSE(history.push(std::make_unique<RenameNodeCommand>(&scene, UUID::generate_v4(), "", "Player")).is_ok());
  CHECK_FALSE(history.can_undo());
}
