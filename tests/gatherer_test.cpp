#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "node_system/managers/drawable_manager.hpp"
#include "node_system/managers/transform_manager.hpp"
#include "node_system/material_gatherer.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/node_types.hpp"
#include "node_system/render_gatherer.hpp"
#include "node_system/scene.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/material_types.hpp"
#include "resources/render_commands.hpp"
#include "resources/resources_context.hpp"

using namespace mole;

namespace {

/** @brief A scene type with only a TransformManager, and one node using it. */
void setup_transform_only_scene(Scene& scene) {
  scene.add_manager(std::make_unique<TransformManager>());
  const std::string managers[] = {TransformManager::TYPE_ID};
  scene.add_node_type("spatial", managers);
  (void)scene.create_node(NodeID::INVALID, "spatial");
}

/** @brief A scene type with a TransformManager and a DrawableManager. */
void setup_drawable_scene(Scene& scene, const NodeSystemContext& node_ctx) {
  scene.add_manager(std::make_unique<TransformManager>());
  scene.add_manager(std::make_unique<DrawableManager>(node_ctx));
  const std::string managers[] = {TransformManager::TYPE_ID, DrawableManager::TYPE_ID};
  scene.add_node_type("sprite", managers);
}

} // anonymous

TEST_CASE("RenderGatherer: fails without a drawable manager") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  setup_transform_only_scene(scene);

  RenderGatherer gatherer;
  CHECK_FALSE(gatherer.gather_render_commands(scene).is_ok());
}

TEST_CASE("MaterialGatherer: fails without a drawable manager") {
  Logger logger;
  Scene scene(&logger, "test_scene");
  setup_transform_only_scene(scene);

  MaterialGatherer gatherer;
  CHECK_FALSE(gatherer.gather_material_ids(scene).is_ok());
}

TEST_CASE("RenderGatherer: gathers a command per visible drawable") {
  Logger logger;
  OSContext os_ctx{
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };
  NodeSystemContext node_ctx{
    .resources_context = &res_ctx
  };
  Scene scene(&logger, "test_scene");
  setup_drawable_scene(scene, node_ctx);

  (void)scene.create_node(NodeID::INVALID, "sprite");
  NodeID hidden = scene.create_node(NodeID::INVALID, "sprite");
  auto r_drawables = scene.get_manager<DrawableManager>();
  REQUIRE(r_drawables.is_ok());
  DrawableManager& drawables = std::move(r_drawables).value();
  REQUIRE(drawables.set_node_visible(hidden, false).is_ok());
  scene.update();

  RenderGatherer gatherer;
  auto r_commands = gatherer.gather_render_commands(scene);
  REQUIRE(r_commands.is_ok());
  CHECK(r_commands.value().size() == 1);
}

TEST_CASE("MaterialGatherer: succeeds with a drawable manager") {
  Logger logger;
  OSContext os_ctx{
    .logger = &logger
  };
  ResourcesContext res_ctx{
    .os_context = &os_ctx
  };
  NodeSystemContext node_ctx{
    .resources_context = &res_ctx
  };
  Scene scene(&logger, "test_scene");
  setup_drawable_scene(scene, node_ctx);
  (void)scene.create_node(NodeID::INVALID, "sprite");

  MaterialGatherer gatherer;
  auto r_material_ids = gatherer.gather_material_ids(scene);
  REQUIRE(r_material_ids.is_ok());
  // No material was set, so every drawable slot holds the default MaterialID::INVALID
  CHECK(r_material_ids.value() == std::vector<MaterialID>{MaterialID::INVALID});
}
