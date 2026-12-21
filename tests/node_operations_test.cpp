#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include <doctest/doctest.h>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "osal/logger.hpp"
#include "utils/json_reflector.hpp"

using namespace mole;

namespace {

/** @brief A scene with everything NodeOperations needs, wired like SceneSession does. */
struct Fixture {
  Logger logger;
  Scene scene{&logger, "test_scene"};
  SceneSelection selection;
  CommandTimeline timeline;
  CommandHistory history{&timeline};
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonReadReflector>();
  std::unique_ptr<ManagerReflectorBinder<JsonWriteReflector>> write_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonWriteReflector>();
  SceneContext context{
    .scene = &scene,
    .selection = &selection,
    .command_history = &history,
    .node_operations = nullptr,
    .read_binder = read_binder.get(),
    .write_binder = write_binder.get()
  };
  NodeOperations operations{context};
};

} // anonymous

TEST_CASE("NodeOperations: create_child creates under the parent, selects it, and is undoable") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");

  auto r_created = f.operations.create_child(parent, "node");
  REQUIRE(r_created.is_ok());
  NodeID created = std::move(r_created).value();
  REQUIRE(f.scene.is_node_valid(created));
  CHECK(f.scene.get_nodes_parent(created) == parent);
  CHECK(f.selection.get_selected() == created);

  REQUIRE(f.history.undo().is_ok());
  CHECK(!f.scene.is_node_valid(created));
  CHECK(f.scene.get_nodes_children(parent).empty());
}

TEST_CASE("NodeOperations: create_child with NodeID::INVALID creates a root node") {
  Fixture f;
  auto r_created = f.operations.create_child(NodeID::INVALID, "node");
  REQUIRE(r_created.is_ok());
  NodeID created = std::move(r_created).value();
  REQUIRE(f.scene.is_node_valid(created));
  CHECK(f.scene.get_nodes_parent(created) == NodeID::INVALID);
}

TEST_CASE("NodeOperations: create_child under a destroyed parent fails and pushes nothing") {
  Fixture f;
  NodeID keep = f.scene.create_node(NodeID::INVALID, "node");
  NodeID gone = f.scene.create_node(NodeID::INVALID, "node");
  f.scene.destroy_node(gone);

  CHECK(!f.operations.create_child(gone, "node").is_ok());
  CHECK(f.scene.get_root_nodes().size() == 1);

  REQUIRE(f.history.undo().is_ok()); // no-op, nothing was recorded
  CHECK(f.scene.is_node_valid(keep));
  CHECK(f.scene.get_root_nodes().size() == 1);
}

TEST_CASE("NodeOperations: destroy fixes up the selection") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");
  NodeID other = f.scene.create_node(NodeID::INVALID, "node");

  SUBCASE("selection inside the destroyed subtree is cleared") {
    f.selection.select(child);
    REQUIRE(f.operations.destroy(parent).is_ok());
    CHECK(!f.scene.is_node_valid(parent));
    CHECK(!f.scene.is_node_valid(child));
    CHECK(f.selection.get_selected() == NodeID::INVALID);
  }

  SUBCASE("an unrelated selection is kept") {
    f.selection.select(other);
    REQUIRE(f.operations.destroy(parent).is_ok());
    CHECK(f.selection.get_selected() == other);
  }
}

TEST_CASE("NodeOperations: can_reparent") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");
  NodeID grandchild = f.scene.create_node(child, "node");

  CHECK(!f.operations.can_reparent(child, child));         // self
  CHECK(!f.operations.can_reparent(parent, grandchild));   // descendant
  CHECK(!f.operations.can_reparent(child, parent));        // current parent
  CHECK(f.operations.can_reparent(child, NodeID::INVALID)); // root from a child
  CHECK(!f.operations.can_reparent(parent, NodeID::INVALID)); // already at the root
}

TEST_CASE("NodeOperations: reparent is undoable") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");

  REQUIRE(f.operations.reparent(child, NodeID::INVALID).is_ok());
  CHECK(f.scene.get_nodes_parent(child) == NodeID::INVALID);

  REQUIRE(f.history.undo().is_ok());
  CHECK(f.scene.get_nodes_parent(child) == parent);
}

TEST_CASE("NodeOperations: rename sets the name, is undoable, and skips an unchanged name") {
  Fixture f;
  f.scene.add_manager(std::make_unique<NameManager>());
  const std::string managers[] = {NameManager::TYPE_ID};
  f.scene.add_node_type("named", managers);
  NodeID node = f.scene.create_node(NodeID::INVALID, "named");
  auto r_names = f.scene.get_manager<NameManager>();
  REQUIRE(r_names.is_ok());
  const NameManager& names = std::move(r_names).value();
  const std::string default_name = std::string(names.get_name(node).value());

  REQUIRE(f.operations.rename(node, "Player").is_ok());
  CHECK(names.get_name(node).value() == "Player");

  REQUIRE(f.history.undo().is_ok());
  CHECK(names.get_name(node).value() == default_name);
  CHECK_FALSE(f.history.can_undo());

  REQUIRE(f.history.redo().is_ok());
  CHECK(names.get_name(node).value() == "Player");

  const uint64_t stamp = f.history.get_undo_stamp();
  REQUIRE(f.operations.rename(node, "Player").is_ok());
  CHECK(f.history.get_undo_stamp() == stamp);
}

TEST_CASE("NodeOperations: rename fails for a node without a name") {
  Fixture f;
  NodeID unnamed = f.scene.create_node(NodeID::INVALID, "node");

  SUBCASE("the scene type has no name manager") {
    CHECK_FALSE(f.operations.rename(unnamed, "Player").is_ok());
  }

  SUBCASE("the node type doesn't use the name manager") {
    f.scene.add_manager(std::make_unique<NameManager>());
    CHECK_FALSE(f.operations.rename(unnamed, "Player").is_ok());
  }

  CHECK_FALSE(f.history.can_undo());
}
