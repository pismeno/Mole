#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/asset_actions.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/states/workspace/asset_tree.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/commands/rename_asset_command.hpp"
#include "editor/editor_context.hpp"
#include "editor/idesktop_shell.hpp"
#include "editor/states/workspace/iscene_modals.hpp"
#include "editor/states/workspace/idocument_opener.hpp"
#include "editor/states/workspace/iworkspace_modals.hpp"
#include "editor/states/workspace/node_operations.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_selection.hpp"
#include "node_system/engine_managers.hpp"
#include "node_system/manager_reflector_binder_factory.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "osal/ifile_system.hpp"
#include "osal/ilog_sink.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/asset_manager.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

using namespace mole;

namespace {

/** @brief Records the add node requests instead of showing the type picker. */
class FakeSceneModals : public ISceneModals {
public:
  void request_add_node(NodeID parent_id) override {
    add_node_requests.push_back(parent_id);
  }

  void request_node_rename(NodeID node_id) override {
    node_rename_requests.push_back(node_id);
  }

  std::vector<NodeID> add_node_requests;
  std::vector<NodeID> node_rename_requests;
};

/** @brief A scene wired like SceneSession does, plus the action registry. */
struct Fixture {
  Fixture() {
    context.node_operations = &operations;
  }

  /** @brief ActionContext for the fixture's scene, like SceneSession's shortcuts; the scene actions use neither editor systems nor project assets. */
  [[nodiscard]] ActionContext make_action_context(NodeID node = NodeID::INVALID) {
    return ActionContext{
      .editor_context = editor_context,
      .project_assets = nullptr,
      .scene_context = &context,
      .command_timeline = &timeline,
      .node = node
    };
  }

  Logger logger;
  OSContext os_context{
    .file_system = nullptr,
    .logger = &logger
  };
  Scene scene{&logger, "test_scene"};
  SceneSelection selection;
  CommandTimeline timeline;
  CommandHistory history{&timeline};
  FakeSceneModals scene_modals;
  std::unique_ptr<ManagerReflectorBinder<JsonReadReflector>> read_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonReadReflector>();
  std::unique_ptr<ManagerReflectorBinder<JsonWriteReflector>> write_binder = ManagerReflectorBinderFactory<EngineManagers>::create_binder<JsonWriteReflector>();
  SceneContext context{
    .scene = &scene,
    .selection = &selection,
    .command_history = &history,
    .node_operations = nullptr,
    .scene_modals = &scene_modals,
    .read_binder = read_binder.get(),
    .write_binder = write_binder.get()
  };
  NodeOperations operations{context};
  EditorContext editor_context{
    .os_context = &os_context
  };
  std::unique_ptr<ActionRegistry> registry = std::move(ActionRegistry::create(editor_context)).value();
};

/** @brief Records the paths it is asked to open or reveal instead of calling the OS shell. */
class FakeDesktopShell : public IDesktopShell {
public:
  Result<void> open_path(const std::filesystem::path& path) override {
    opened.push_back(path);
    return mole::ok();
  }

  Result<void> reveal_path(const std::filesystem::path& path) override {
    revealed.push_back(path);
    return mole::ok();
  }

  std::vector<std::filesystem::path> opened;
  std::vector<std::filesystem::path> revealed;
};

/** @brief Records the modals it is asked to open instead of showing them. */
class FakeWorkspaceModals : public IWorkspaceModals {
public:
  void request_rename_asset(std::string path) override {
    rename_requests.push_back(std::move(path));
  }

  void request_confirmation(std::string what, std::function<Result<void>()> /*on_confirm*/) override {
    confirmation_requests.push_back(std::move(what));
  }

  std::vector<std::string> rename_requests;
  std::vector<std::string> confirmation_requests;
};

/** @brief Records the scenes and materials it is asked to open instead of opening them. */
class FakeDocumentOpener : public IDocumentOpener {
public:
  void request_scene_load(std::string path) override {
    load_requests.push_back(std::move(path));
  }

  void request_material_open(std::string path) override {
    material_requests.push_back(std::move(path));
  }

  std::vector<std::string> load_requests;
  std::vector<std::string> material_requests;
};

/** @brief Counts error records. */
class ErrorCountSink : public ILogSink {
public:
  explicit ErrorCountSink(int* error_count) : error_count(error_count) {}

  void write(ELogLevel level, std::string_view, std::chrono::system_clock::time_point) override {
    if (level == ELogLevel::Error) ++*error_count;
  }

private:
  int* error_count;
};

} // anonymous

TEST_CASE("ActionRegistry: create registers every built-in action") {
  Logger logger;
  OSContext os_context{
    .file_system = nullptr,
    .logger = &logger
  };
  EditorContext editor_context{
    .os_context = &os_context
  };
  auto r_registry = ActionRegistry::create(editor_context);
  REQUIRE(r_registry.is_ok());
  std::unique_ptr<ActionRegistry> registry = std::move(r_registry).value();

  for (std::string_view id : {EDIT_UNDO, EDIT_REDO, NODE_ADD, NODE_DELETE, ASSET_FILE_OPEN, ASSET_FILE_RENAME, ASSET_FILE_DELETE, ASSET_SCENE_OPEN}) {
    auto r_action = registry->find(id);
    REQUIRE(r_action.is_ok());
    CHECK(r_action.value().get().id == id);
  }
}

TEST_CASE("ActionRegistry: unknown ids") {
  Fixture f;
  ActionContext action_context = f.make_action_context();

  CHECK(!f.registry->find("no.such.action").is_ok());
  CHECK(!f.registry->is_action_enabled("no.such.action", action_context));
  CHECK(!f.registry->queue_action("no.such.action", action_context).is_ok());

  // An empty queue does nothing
  f.registry->run_queued_actions();
  CHECK(!f.history.can_undo());
}

TEST_CASE("ActionRegistry: scene actions are disabled without a scene") {
  Fixture f;
  NodeID node = f.scene.create_node(NodeID::INVALID, "node");
  REQUIRE(f.operations.create_child(NodeID::INVALID, "node").is_ok());
  REQUIRE(f.history.can_undo());

  // A scene-independent caller (e.g. the asset browser) has no SceneContext or timeline, even when it names a node
  ActionContext action_context{
    .editor_context = f.editor_context,
    .project_assets = nullptr,
    .node = node
  };
  for (std::string_view id : {EDIT_UNDO, EDIT_REDO, NODE_ADD, NODE_DELETE}) {
    CAPTURE(id);
    CHECK(!f.registry->is_action_enabled(id, action_context));
    REQUIRE(f.registry->queue_action(id, action_context).is_ok());
  }
  f.registry->run_queued_actions();
  CHECK(f.scene.is_node_valid(node));
  CHECK(f.history.can_undo());
}

TEST_CASE("ActionRegistry: edit.undo and edit.redo only need the timeline") {
  Fixture f;
  REQUIRE(f.operations.create_child(NodeID::INVALID, "node").is_ok());
  REQUIRE(f.scene.get_root_nodes().size() == 1);

  ActionContext action_context{
    .editor_context = f.editor_context,
    .project_assets = nullptr,
    .command_timeline = &f.timeline
  };
  REQUIRE(f.registry->queue_action(EDIT_UNDO, action_context).is_ok());
  f.registry->run_queued_actions();
  CHECK(f.scene.get_root_nodes().empty());

  REQUIRE(f.registry->queue_action(EDIT_REDO, action_context).is_ok());
  f.registry->run_queued_actions();
  CHECK(f.scene.get_root_nodes().size() == 1);
}

TEST_CASE("ActionRegistry: node.add") {
  Fixture f;

  SUBCASE("requests the type picker for the root once the queue runs") {
    ActionContext action_context = f.make_action_context(NodeID::INVALID);
    CHECK(f.registry->is_action_enabled(NODE_ADD, action_context));
    REQUIRE(f.registry->queue_action(NODE_ADD, action_context).is_ok());
    CHECK(f.scene_modals.add_node_requests.empty());

    f.registry->run_queued_actions();
    REQUIRE(f.scene_modals.add_node_requests.size() == 1);
    CHECK(f.scene_modals.add_node_requests[0] == NodeID::INVALID);
    // Nothing is created until the modal commits
    CHECK(!f.history.can_undo());
  }

  SUBCASE("requests it for a valid parent") {
    NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
    REQUIRE(f.registry->queue_action(NODE_ADD, f.make_action_context(parent)).is_ok());
    f.registry->run_queued_actions();
    REQUIRE(f.scene_modals.add_node_requests.size() == 1);
    CHECK(f.scene_modals.add_node_requests[0] == parent);
  }

  SUBCASE("is disabled for a destroyed node and without scene modals") {
    NodeID node = f.scene.create_node(NodeID::INVALID, "node");
    f.scene.destroy_node(node);
    ActionContext stale_context = f.make_action_context(node);
    CHECK(!f.registry->is_action_enabled(NODE_ADD, stale_context));
    REQUIRE(f.registry->queue_action(NODE_ADD, stale_context).is_ok());

    f.context.scene_modals = nullptr;
    ActionContext root_context = f.make_action_context(NodeID::INVALID);
    CHECK(!f.registry->is_action_enabled(NODE_ADD, root_context));
    REQUIRE(f.registry->queue_action(NODE_ADD, root_context).is_ok());

    f.registry->run_queued_actions();
    CHECK(f.scene_modals.add_node_requests.empty());
  }
}

TEST_CASE("ActionRegistry: node.delete") {
  Fixture f;
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");
  f.selection.select(child);

  SUBCASE("is disabled without a valid target and does nothing") {
    ActionContext action_context = f.make_action_context();
    CHECK(!f.registry->is_action_enabled(NODE_DELETE, action_context));
    REQUIRE(f.registry->queue_action(NODE_DELETE, action_context).is_ok());
    f.registry->run_queued_actions();
    CHECK(f.scene.is_node_valid(parent));
    CHECK(!f.history.can_undo());
  }

  SUBCASE("destroys the target through NodeOperations and is undoable") {
    ActionContext action_context = f.make_action_context(parent);
    CHECK(f.registry->is_action_enabled(NODE_DELETE, action_context));
    REQUIRE(f.registry->queue_action(NODE_DELETE, action_context).is_ok());
    f.registry->run_queued_actions();
    CHECK(!f.scene.is_node_valid(parent));
    CHECK(!f.scene.is_node_valid(child));
    CHECK(!f.selection.get_selected().is_valid());

    // The stale NodeID fails the generation check, so the action is disabled again
    CHECK(!f.registry->is_action_enabled(NODE_DELETE, action_context));

    REQUIRE(f.registry->queue_action(EDIT_UNDO, action_context).is_ok());
    f.registry->run_queued_actions();
    CHECK(f.scene.get_root_nodes().size() == 1);
  }
}

TEST_CASE("ActionRegistry: queued actions run only when the queue runs") {
  Fixture f;
  NodeID node = f.scene.create_node(NodeID::INVALID, "node");

  REQUIRE(f.registry->queue_action(NODE_DELETE, f.make_action_context(node)).is_ok());
  CHECK(f.scene.is_node_valid(node));
  CHECK(!f.history.can_undo());

  f.registry->run_queued_actions();
  CHECK(!f.scene.is_node_valid(node));

  // The queue was drained, running it again does nothing
  REQUIRE(f.registry->queue_action(EDIT_UNDO, f.make_action_context()).is_ok());
  f.registry->run_queued_actions();
  f.registry->run_queued_actions();
  CHECK(f.scene.get_root_nodes().size() == 1);
}

TEST_CASE("ActionRegistry: a target that goes stale before the queue runs is skipped") {
  Fixture f;
  int error_count = 0;
  f.logger.add_sink(std::make_unique<ErrorCountSink>(&error_count));
  NodeID parent = f.scene.create_node(NodeID::INVALID, "node");
  NodeID child = f.scene.create_node(parent, "node");

  // Both are valid when queued; deleting the parent destroys the child before its own entry runs
  REQUIRE(f.registry->queue_action(NODE_DELETE, f.make_action_context(parent)).is_ok());
  REQUIRE(f.registry->queue_action(NODE_DELETE, f.make_action_context(child)).is_ok());
  f.registry->run_queued_actions();

  CHECK(!f.scene.is_node_valid(parent));
  CHECK(!f.scene.is_node_valid(child));
  CHECK(error_count == 0);
}

TEST_CASE("ActionRegistry: a disabled action is not queued") {
  Fixture f;
  REQUIRE(f.registry->queue_action(NODE_DELETE, f.make_action_context(NodeID::INVALID)).is_ok());
  f.registry->run_queued_actions();
  CHECK(!f.history.can_undo());
}

TEST_CASE("ActionRegistry: asset.scene.open") {
  Fixture f;
  int error_count = 0;
  f.logger.add_sink(std::make_unique<ErrorCountSink>(&error_count));
  FakeDocumentOpener opener;

  // Like the asset browser's row for a file cooked into one scene asset
  auto make_action_context = [&](std::string_view asset_path, EAssetType type) {
    ActionContext context = f.make_action_context();
    context.document_opener = &opener;
    context.asset_path = asset_path;
    context.asset = AssetRef{
      .uuid = UUID{},
      .type = type
    };
    return context;
  };

  SUBCASE("requests the scene load once the queue runs") {
    std::string path = "level.scene.json";
    REQUIRE(f.registry->queue_action(ASSET_SCENE_OPEN, make_action_context(path, EAssetType::Scene)).is_ok());
    // The registry copies the target at queue time
    path = "overwritten.scene.json";
    CHECK(opener.load_requests.empty());

    f.registry->run_queued_actions();
    REQUIRE(opener.load_requests.size() == 1);
    CHECK(opener.load_requests[0] == "level.scene.json");
    CHECK(error_count == 0);
  }

  SUBCASE("is disabled for other asset types, without a path, and without a document opener") {
    CHECK(f.registry->is_action_enabled(ASSET_SCENE_OPEN, make_action_context("level.scene.json", EAssetType::Scene)));
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_SCENE_OPEN, make_action_context("a.txt", EAssetType::Unkown)));
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_SCENE_OPEN, make_action_context("", EAssetType::Scene)));

    ActionContext context = make_action_context("level.scene.json", EAssetType::Scene);
    context.document_opener = nullptr;
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_SCENE_OPEN, context));
  }
}

TEST_CASE("ActionRegistry: asset.material.open") {
  Fixture f;
  int error_count = 0;
  f.logger.add_sink(std::make_unique<ErrorCountSink>(&error_count));
  FakeDocumentOpener opener;

  auto make_action_context = [&](std::string_view asset_path, EAssetType type) {
    ActionContext context = f.make_action_context();
    context.document_opener = &opener;
    context.asset_path = asset_path;
    context.asset = AssetRef{
      .uuid = UUID{},
      .type = type
    };
    return context;
  };

  SUBCASE("requests the material open once the queue runs") {
    REQUIRE(f.registry->queue_action(ASSET_MATERIAL_OPEN, make_action_context("brick.mat", EAssetType::Material)).is_ok());
    CHECK(opener.material_requests.empty());

    f.registry->run_queued_actions();
    REQUIRE(opener.material_requests.size() == 1);
    CHECK(opener.material_requests[0] == "brick.mat");
    CHECK(opener.load_requests.empty());
    CHECK(error_count == 0);
  }

  SUBCASE("is disabled for other asset types, without a path, and without a document opener") {
    CHECK(f.registry->is_action_enabled(ASSET_MATERIAL_OPEN, make_action_context("brick.mat", EAssetType::Material)));
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_MATERIAL_OPEN, make_action_context("level.scene.json", EAssetType::Scene)));
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_MATERIAL_OPEN, make_action_context("", EAssetType::Material)));

    ActionContext context = make_action_context("brick.mat", EAssetType::Material);
    context.document_opener = nullptr;
    CHECK_FALSE(f.registry->is_action_enabled(ASSET_MATERIAL_OPEN, context));
  }
}

TEST_CASE("ActionRegistry: asset actions") {
  auto r_fs = IFileSystem::create();
  REQUIRE(r_fs.is_ok());
  auto fs = std::move(r_fs).value();

  std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "mole_action_registry_test";
  std::filesystem::remove_all(temp_dir);
  std::filesystem::create_directories(temp_dir / "assets");
  std::filesystem::create_directories(temp_dir / "cache");
  fs->mount("project", temp_dir);
  fs->mount("assets", temp_dir / "cache");
  REQUIRE(fs->write_bytes("project://assets/a.txt", {1}).is_ok());

  Logger logger;
  int error_count = 0;
  logger.add_sink(std::make_unique<ErrorCountSink>(&error_count));
  OSContext os_context{
    .file_system = fs.get(),
    .logger = &logger
  };
  ResourcesContext resources_context{
    .os_context = &os_context
  };
  auto r_manager = AssetManager::create(resources_context);
  REQUIRE(r_manager.is_ok());
  auto manager = std::move(r_manager).value();
  resources_context.asset_manager = manager.get();

  FakeDesktopShell shell;
  EditorContext editor_context{
    .os_context = &os_context,
    .resources_context = &resources_context,
    .desktop_shell = &shell
  };
  ProjectAssets assets(editor_context);
  CommandTimeline timeline;
  CommandHistory asset_history(&timeline);
  FakeWorkspaceModals modals;
  auto r_registry = ActionRegistry::create(editor_context);
  REQUIRE(r_registry.is_ok());
  std::unique_ptr<ActionRegistry> registry = std::move(r_registry).value();

  // Like the asset browser: an asset history and the workspace modals, but no scene and no timeline
  auto make_action_context = [&](std::string_view asset_path) {
    return ActionContext{
      .editor_context = editor_context,
      .project_assets = &assets,
      .asset_history = &asset_history,
      .workspace_modals = &modals,
      .asset_path = asset_path
    };
  };

  SUBCASE("opens the real path once the queue runs") {
    REQUIRE(registry->queue_action(ASSET_FILE_OPEN, make_action_context("a.txt")).is_ok());
    CHECK(shell.opened.empty());

    registry->run_queued_actions();
    REQUIRE(shell.opened.size() == 1);
    CHECK(shell.opened[0].lexically_normal() == (temp_dir / "assets" / "a.txt").lexically_normal());
    CHECK(shell.revealed.empty());
    CHECK(error_count == 0);
  }

  SUBCASE("is disabled without a target") {
    for (std::string_view id : {ASSET_FILE_OPEN, ASSET_FILE_RENAME, ASSET_FILE_DELETE}) {
      CAPTURE(id);
      CHECK(!registry->is_action_enabled(id, make_action_context("")));
    }
  }

  SUBCASE("an escaping path logs a failure and opens nothing") {
    REQUIRE(registry->queue_action(ASSET_FILE_OPEN, make_action_context("../x")).is_ok());
    registry->run_queued_actions();
    CHECK(shell.opened.empty());
    CHECK(error_count == 1);
  }

  SUBCASE("asset_file.rename requests the rename modal once the queue runs") {
    REQUIRE(registry->queue_action(ASSET_FILE_RENAME, make_action_context("a.txt")).is_ok());
    CHECK(modals.rename_requests.empty());

    registry->run_queued_actions();
    REQUIRE(modals.rename_requests.size() == 1);
    CHECK(modals.rename_requests[0] == "a.txt");
    // The modal renames on confirm; the request itself changes and records nothing
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK_FALSE(asset_history.can_undo());
    CHECK(error_count == 0);
  }

  SUBCASE("asset_file.rename copies the target at queue time") {
    std::string path = "a.txt";
    REQUIRE(registry->queue_action(ASSET_FILE_RENAME, make_action_context(path)).is_ok());
    path = "overwritten.txt";

    registry->run_queued_actions();
    REQUIRE(modals.rename_requests.size() == 1);
    CHECK(modals.rename_requests[0] == "a.txt");
  }

  SUBCASE("asset_file.delete deletes once the queue runs") {
    REQUIRE(assets.rebuild_asset_tree().is_ok());
    REQUIRE(assets.get_tree().find_file("a.txt") != AssetTree::INVALID_INDEX);
    REQUIRE(registry->queue_action(ASSET_FILE_DELETE, make_action_context("a.txt")).is_ok());
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));

    registry->run_queued_actions();
    CHECK(error_count == 0);
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK(assets.get_tree().find_file("a.txt") == AssetTree::INVALID_INDEX);
    CHECK(asset_history.can_undo());
  }

  SUBCASE("asset_file.delete of a missing file logs a failure and records nothing") {
    REQUIRE(registry->queue_action(ASSET_FILE_DELETE, make_action_context("missing.txt")).is_ok());
    registry->run_queued_actions();
    CHECK(error_count == 1);
    CHECK_FALSE(asset_history.can_undo());
  }

  SUBCASE("delete is disabled without an asset history, rename without the workspace modals") {
    ActionContext context = make_action_context("a.txt");
    context.asset_history = nullptr;
    CHECK(registry->is_action_enabled(ASSET_FILE_OPEN, context));
    CHECK(registry->is_action_enabled(ASSET_FILE_RENAME, context));
    CHECK_FALSE(registry->is_action_enabled(ASSET_FILE_DELETE, context));

    context.workspace_modals = nullptr;
    CHECK(registry->is_action_enabled(ASSET_FILE_OPEN, context));
    CHECK_FALSE(registry->is_action_enabled(ASSET_FILE_RENAME, context));
  }

  SUBCASE("edit.undo and edit.redo reverse rename and delete in edit order") {
    // Pushed directly, the way the rename modal does on confirm
    REQUIRE(asset_history.push(std::make_unique<RenameAssetCommand>(&assets, "a.txt", "b.txt")).is_ok());
    REQUIRE(registry->queue_action(ASSET_FILE_DELETE, make_action_context("b.txt")).is_ok());
    registry->run_queued_actions();
    REQUIRE_FALSE(std::filesystem::exists(temp_dir / "assets" / "b.txt"));

    ActionContext edit_context = make_action_context("");
    edit_context.command_timeline = &timeline;
    REQUIRE(registry->queue_action(EDIT_UNDO, edit_context).is_ok());
    registry->run_queued_actions();
    CHECK(std::filesystem::exists(temp_dir / "assets" / "b.txt"));
    CHECK(assets.get_tree().find_file("b.txt") != AssetTree::INVALID_INDEX);

    REQUIRE(registry->queue_action(EDIT_UNDO, edit_context).is_ok());
    registry->run_queued_actions();
    CHECK(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "b.txt"));

    REQUIRE(registry->queue_action(EDIT_REDO, edit_context).is_ok());
    REQUIRE(registry->queue_action(EDIT_REDO, edit_context).is_ok());
    registry->run_queued_actions();
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "a.txt"));
    CHECK_FALSE(std::filesystem::exists(temp_dir / "assets" / "b.txt"));
    CHECK(error_count == 0);
  }

  std::filesystem::remove_all(temp_dir);
}
