#include <cstdint>
#include <memory>
#include <utility>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/commands/edit_material_command.hpp"
#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/material_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

using namespace mole;

namespace {

/** @brief A pool with one material linked to a UUID (like a material asset), holding roughness = 0.5. */
struct Fixture {
  Fixture() {
    nlohmann::json json{
      {"vertex_shader", UUID{}.to_string()},
      {"fragment_shader", UUID{}.to_string()},
      {"properties", nlohmann::json::array({
        {
          {"name", "roughness"},
          {"type", static_cast<uint32_t>(EMaterialPropertyType::Float)},
          {"value", 0.5f}
        }
      })}
    };
    JsonReadReflector reader(json);
    auto r_id = pool.load_material(reader, uuid);
    REQUIRE(r_id.is_ok());
    id = r_id.value();
  }

  [[nodiscard]] Material current() const {
    auto r_material = pool.get(id);
    REQUIRE(r_material.is_ok());
    return r_material.value();
  }

  [[nodiscard]] uint32_t version() const {
    auto r_version = pool.get_version(id);
    REQUIRE(r_version.is_ok());
    return r_version.value();
  }

  ResourcesContext resources_context{};
  MaterialPool pool{resources_context};
  UUID uuid = UUID::generate_v4();
  MaterialID id = MaterialID::INVALID;
  CommandTimeline timeline;
  CommandHistory history{&timeline};
};

} // anonymous

TEST_CASE("EditMaterialCommand: execute, undo and redo swap whole materials") {
  Fixture f;
  const Material before = f.current();
  REQUIRE(std::get<float>(before.properties.at("roughness")) == 0.5f);

  // after drops roughness and adds metallic, so undo must restore a removed property
  Material after = before;
  after.properties.erase("roughness");
  after.properties["metallic"] = 1.0f;

  const uint32_t version_0 = f.version();
  REQUIRE(f.history.push(std::make_unique<EditMaterialCommand>(&f.pool, f.uuid, before, after)).is_ok());

  Material executed = f.current();
  CHECK(executed.properties.size() == 1);
  CHECK(std::get<float>(executed.properties.at("metallic")) == 1.0f);
  const uint32_t version_1 = f.version();
  CHECK(version_1 > version_0);

  REQUIRE(f.history.undo().is_ok());
  Material undone = f.current();
  CHECK(undone.properties.size() == 1);
  CHECK(std::get<float>(undone.properties.at("roughness")) == 0.5f);
  const uint32_t version_2 = f.version();
  CHECK(version_2 > version_1);

  REQUIRE(f.history.redo().is_ok());
  Material redone = f.current();
  CHECK(redone.properties.size() == 1);
  CHECK(std::get<float>(redone.properties.at("metallic")) == 1.0f);
  CHECK(f.version() > version_2);

  // The UUID still maps to the same entry
  auto r_id = f.pool.get_id(f.uuid);
  REQUIRE(r_id.is_ok());
  CHECK(r_id.value() == f.id);
}

TEST_CASE("EditMaterialCommand: fails when the material is gone") {
  Fixture f;
  const Material before = f.current();
  // Never marked, so the second sweep collects it
  f.pool.sweep(0);
  f.pool.sweep(0);
  REQUIRE_FALSE(f.pool.is_valid(f.id));

  EditMaterialCommand command(&f.pool, f.uuid, before, before);
  CHECK_FALSE(command.execute().is_ok());
  CHECK_FALSE(command.undo().is_ok());
}
