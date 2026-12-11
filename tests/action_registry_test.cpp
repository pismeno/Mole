#include <memory>

#include <doctest/doctest.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/actions/scene_actions.hpp"
#include "editor/command_history.hpp"
#include "editor/node_operations.hpp"
#include "editor/scene_context.hpp"
#include "editor/scene_selection.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "osal/logger.hpp"
#include "utils/json_reflector.hpp"

using namespace mole;

namespace {

/** @brief A scene wired like SceneSession does, plus the action registry. */
struct Fixture {
  Fixture() {
    context.node_operations = &operations;
  }

  Logger logger;
  Scene scene{&logger, "test_scene"};
  SceneSelection selection;
  CommandHistory history;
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
  std::unique_ptr<ActionRegistry> registry = std::move(ActionRegistry::create()).value();
};

} // anonymous

TEST_CASE("ActionRegistry: create registers every built-in action") {
  auto r_registry = ActionRegistry::create();
  REQUIRE(r_registry.is_ok());
  std::unique_ptr<ActionRegistry> registry = std::move(r_registry).value();

  for (std::string_view id : {EDIT_UNDO, EDIT_REDO, NODE_DELETE, SCENE_SAVE}) {
    auto r_action = registry->find(id);
    REQUIRE(r_action.is_ok());
    CHECK(r_action.value().get().id == id);
  }
}

TEST_CASE("ActionRegistry: unknown ids") {
  Fixture f;
  ActionContext action_context{
    .scene_context = f.context
  };

  CHECK(!f.registry->find("no.such.action").is_ok());
  CHECK(!f.registry->is_action_enabled("no.such.action", action_context));
  CHECK(!f.registry->run_action("no.such.action", action_context).is_ok());
}

TEST_CASE("ActionRegistry: node.delete") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");
  f.selection.select(child);

  SUBCASE("is disabled without a valid target and does nothing") {
    ActionContext action_context{
      .scene_context = f.context
    };
    CHECK(!f.registry->is_action_enabled(NODE_DELETE, action_context));
    REQUIRE(f.registry->run_action(NODE_DELETE, action_context).is_ok());
    CHECK(f.scene.is_node_valid(parent));
    CHECK(!f.history.can_undo());
  }

  SUBCASE("destroys the target through NodeOperations and is undoable") {
    ActionContext action_context{
      .scene_context = f.context,
      .node = parent
    };
    CHECK(f.registry->is_action_enabled(NODE_DELETE, action_context));
    REQUIRE(f.registry->run_action(NODE_DELETE, action_context).is_ok());
    CHECK(!f.scene.is_node_valid(parent));
    CHECK(!f.scene.is_node_valid(child));
    CHECK(!f.selection.get_selected().is_valid());

    // The stale NodeID fails the generation check, so the action is disabled again
    CHECK(!f.registry->is_action_enabled(NODE_DELETE, action_context));

    REQUIRE(f.registry->run_action(EDIT_UNDO, action_context).is_ok());
    CHECK(f.scene.get_root_nodes().size() == 1);
  }
}

TEST_CASE("ActionRegistry: edit.undo and edit.redo follow the command history") {
  Fixture f;
  ActionContext action_context{
    .scene_context = f.context
  };
  CHECK(!f.registry->is_action_enabled(EDIT_UNDO, action_context));
  CHECK(!f.registry->is_action_enabled(EDIT_REDO, action_context));
  REQUIRE(f.registry->run_action(EDIT_UNDO, action_context).is_ok());

  auto r_created = f.operations.create_child(NodeID::INVALID, "node");
  REQUIRE(r_created.is_ok());
  NodeID created = std::move(r_created).value();
  CHECK(f.registry->is_action_enabled(EDIT_UNDO, action_context));
  CHECK(!f.registry->is_action_enabled(EDIT_REDO, action_context));

  REQUIRE(f.registry->run_action(EDIT_UNDO, action_context).is_ok());
  CHECK(!f.scene.is_node_valid(created));
  CHECK(!f.registry->is_action_enabled(EDIT_UNDO, action_context));
  CHECK(f.registry->is_action_enabled(EDIT_REDO, action_context));

  REQUIRE(f.registry->run_action(EDIT_REDO, action_context).is_ok());
  CHECK(f.scene.get_root_nodes().size() == 1);
  CHECK(f.registry->is_action_enabled(EDIT_UNDO, action_context));
}
