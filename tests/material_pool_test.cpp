#include <cstdint>
#include <utility>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/material_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/uuid.hpp"

using namespace mole;

namespace {

/** @brief Destroys every material in `pool` by sweeping twice without marking (the first sweep is a new entry's grace). */
void sweep_all_unmarked(MaterialPool& pool) {
  pool.sweep(0);
  pool.sweep(0);
}

} // anonymous

TEST_CASE("MaterialPool: Basic Add and Validity") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  Material mat;

  MaterialID id = pool.add(std::move(mat));

  CHECK(id != MaterialID::INVALID);
  CHECK(pool.is_valid(id));
  CHECK_FALSE(pool.is_valid(MaterialID::INVALID));
  CHECK_FALSE(pool.is_valid(MaterialID::from(999, 0)));
}

TEST_CASE("MaterialPool: get returns the material by reference") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  Material mat;
  mat.properties["roughness"] = 0.5f;
  mat.properties["albedo_tint"] = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);

  MaterialID id = pool.add(std::move(mat));
  REQUIRE(pool.is_valid(id));

  SUBCASE("get returns the stored material") {
    auto r_material = pool.get(id);
    REQUIRE(r_material.is_ok());
    const Material& material = r_material.value();
    CHECK(material.properties.size() == 2);
    CHECK(std::get<float>(material.properties.at("roughness")) == 0.5f);
    CHECK(std::get<glm::vec4>(material.properties.at("albedo_tint")) == glm::vec4(1.0f, 0.0f, 0.0f, 1.0f));
    CHECK(material.properties.find("non_existent") == material.properties.end());
  }

  SUBCASE("get reflects later mutations through a fresh lookup") {
    REQUIRE(pool.set_property(id, "roughness", 0.25f).is_ok());
    auto r_material = pool.get(id);
    REQUIRE(r_material.is_ok());
    CHECK(std::get<float>(r_material.value().get().properties.at("roughness")) == 0.25f);
  }

  SUBCASE("get fails for invalid and swept IDs") {
    CHECK_FALSE(pool.get(MaterialID::INVALID).is_ok());
    sweep_all_unmarked(pool);
    CHECK_FALSE(pool.get(id).is_ok());
  }

  SUBCASE("get by UUID fails for unknown and nil UUIDs") {
    CHECK_FALSE(pool.get(UUID{}).is_ok());
    CHECK_FALSE(pool.get(UUID::generate_v4()).is_ok());
  }
}

TEST_CASE("MaterialPool: Version increases on set_property and mutators") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  Material mat;
  MaterialID id = pool.add(std::move(mat));

  auto r_initial_version = pool.get_version(id);
  REQUIRE(r_initial_version.is_ok());
  uint32_t initial_version = r_initial_version.value();

  SUBCASE("set_property by ID increments version") {
    REQUIRE(pool.set_property(id, "albedo", 1.0f).is_ok());
    auto r_new_version = pool.get_version(id);
    REQUIRE(r_new_version.is_ok());
    uint32_t new_version = r_new_version.value();

    CHECK(new_version > initial_version);
    CHECK(new_version == initial_version + 1);

    // Calling it again should increment it again
    REQUIRE(pool.set_property(id, "roughness", 0.5f).is_ok());
    CHECK(pool.get_version(id).value() == new_version + 1);

    // Verify properties were stored
    auto r_material = pool.get(id);
    REQUIRE(r_material.is_ok());
    const Material& material = r_material.value();
    CHECK(std::get<float>(material.properties.at("albedo")) == 1.0f);
    CHECK(std::get<float>(material.properties.at("roughness")) == 0.5f);
  }

  SUBCASE("set_vertex_shader and set_fragment_shader increment version") {
    uint32_t v_before = pool.get_version(id).value();
    REQUIRE(pool.set_vertex_shader(id, AssetHandle<VertexShaderAsset>{}).is_ok());
    CHECK(pool.get_version(id).value() == v_before + 1);

    v_before = pool.get_version(id).value();
    REQUIRE(pool.set_fragment_shader(id, AssetHandle<FragmentShaderAsset>{}).is_ok());
    CHECK(pool.get_version(id).value() == v_before + 1);
  }
}

TEST_CASE("MaterialPool: Generations behave correctly on sweep/reuse") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  Material mat;

  MaterialID id1 = pool.add(std::move(mat));
  CHECK(pool.is_valid(id1));

  sweep_all_unmarked(pool);

  // The old ID should now be strictly invalid
  CHECK_FALSE(pool.is_valid(id1));

  // Adding a new material should reuse the slot but bump the generation
  MaterialID id2 = pool.add(Material{});
  CHECK(pool.is_valid(id2));

  // Ensure the pool reuses the same index (standard generational arena behavior)
  CHECK(id1.index() == id2.index());

  // Ensure the generation has been incremented to prevent ABA problems
  CHECK(id2.generation() > id1.generation());

  // Double check that querying the old ID still returns invalid,
  // even though the underlying index is currently in use by id2
  CHECK_FALSE(pool.is_valid(id1));
}

TEST_CASE("MaterialPool: clear() invalidates all existing IDs") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);

  MaterialID id1 = pool.add(Material{});
  MaterialID id2 = pool.add(Material{});

  CHECK(pool.is_valid(id1));
  CHECK(pool.is_valid(id2));

  pool.clear();

  CHECK_FALSE(pool.is_valid(id1));
  CHECK_FALSE(pool.is_valid(id2));

  // After clear, if we add new materials, the generations of the reused indices should still bump
  MaterialID id3 = pool.add(Material{});

  if (id3.index() == id1.index()) {
    CHECK(id3.generation() > id1.generation());
  } else if (id3.index() == id2.index()) {
    CHECK(id3.generation() > id2.generation());
  }
}

namespace {

/** @brief Adds an empty material linked to a fresh UUID, the way a material asset would be. */
std::pair<MaterialID, UUID> add_linked_material(MaterialPool& pool) {
  nlohmann::json json{
    {"vertex_shader", UUID{}.to_string()},
    {"fragment_shader", UUID{}.to_string()},
    {"properties", nlohmann::json::array()}
  };
  UUID uuid = UUID::generate_v4();
  JsonReadReflector reader(json);
  auto r_id = pool.load_material(reader, uuid);
  REQUIRE(r_id.is_ok());
  return {r_id.value(), uuid};
}

} // anonymous

TEST_CASE("MaterialPool: replace") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  auto [id, uuid] = add_linked_material(pool);

  auto r_version = pool.get_version(id);
  REQUIRE(r_version.is_ok());
  uint32_t version = r_version.value();

  SUBCASE("swaps the material, bumps the version and keeps the UUID mapping") {
    Material replacement;
    replacement.properties["roughness"] = 0.5f;
    REQUIRE(pool.replace(id, std::move(replacement)).is_ok());

    auto r_material = pool.get(id);
    REQUIRE(r_material.is_ok());
    const Material& material = r_material.value();
    CHECK(material.properties.size() == 1);
    CHECK(std::get<float>(material.properties.at("roughness")) == 0.5f);

    auto r_new_version = pool.get_version(id);
    REQUIRE(r_new_version.is_ok());
    CHECK(r_new_version.value() > version);

    auto r_id = pool.get_id(uuid);
    REQUIRE(r_id.is_ok());
    CHECK(r_id.value() == id);
    auto r_uuid = pool.get_uuid(id);
    REQUIRE(r_uuid.is_ok());
    CHECK(r_uuid.value() == uuid);
  }

  SUBCASE("fails for an invalid ID") {
    CHECK_FALSE(pool.replace(MaterialID::INVALID, Material{}).is_ok());
    sweep_all_unmarked(pool);
    REQUIRE_FALSE(pool.is_valid(id));
    CHECK_FALSE(pool.replace(id, Material{}).is_ok());
  }
}

TEST_CASE("MaterialPool: mark and sweep") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);

  SUBCASE("mark ignores invalid and stale IDs") {
    MaterialID id = pool.add(Material{});
    sweep_all_unmarked(pool);
    REQUIRE_FALSE(pool.is_valid(id));
    pool.mark(MaterialID::INVALID);
    pool.mark(id);
    MaterialID ids[] = {
      MaterialID::INVALID,
      id,
      MaterialID::from(999, 0)
    };
    pool.mark(ids);
    CHECK_FALSE(pool.is_valid(id));
  }

  SUBCASE("a new material survives its first sweep unmarked") {
    MaterialID id = pool.add(Material{});
    pool.sweep(0);
    CHECK(pool.is_valid(id));
    pool.sweep(0);
    CHECK_FALSE(pool.is_valid(id));
  }

  SUBCASE("an unmarked material survives max_missed_sweeps sweeps and dies on the next") {
    MaterialID id = pool.add(Material{});
    pool.sweep(2); // round it was added in
    pool.sweep(2);
    pool.sweep(2);
    CHECK(pool.is_valid(id));
    pool.sweep(2);
    CHECK_FALSE(pool.is_valid(id));
  }

  SUBCASE("marked materials survive and unmarked ones are destroyed") {
    MaterialID kept = pool.add(Material{});
    MaterialID dropped = pool.add(Material{});
    for (int i = 0; i < 5; ++i) {
      MaterialID roots[] = {
        kept,
        kept
      };
      pool.mark(roots);
      pool.sweep(1);
    }
    CHECK(pool.is_valid(kept));
    CHECK_FALSE(pool.is_valid(dropped));
  }

  SUBCASE("sweeping an entry keeps its UUID mapped to a newer entry") {
    auto [old_id, uuid] = add_linked_material(pool);

    // load_material remaps the UUID to a new entry, leaving the old one alive until it's swept
    nlohmann::json json{
      {"vertex_shader", UUID{}.to_string()},
      {"fragment_shader", UUID{}.to_string()},
      {"properties", nlohmann::json::array()}
    };
    JsonReadReflector reader(json);
    auto r_new_id = pool.load_material(reader, uuid);
    REQUIRE(r_new_id.is_ok());
    MaterialID new_id = r_new_id.value();
    REQUIRE(new_id != old_id);

    for (int i = 0; i < 3; ++i) {
      pool.mark(new_id);
      pool.sweep(0);
    }
    CHECK_FALSE(pool.is_valid(old_id));
    REQUIRE(pool.is_valid(new_id));
    auto r_id = pool.get_id(uuid);
    REQUIRE(r_id.is_ok());
    CHECK(r_id.value() == new_id);
  }
}

TEST_CASE("MaterialPool: save_material writes properties sorted by name") {
  ResourcesContext res_ctx;
  MaterialPool pool(res_ctx);
  Material material;
  material.properties["b"] = 1.0f;
  material.properties["c"] = 2.0f;
  material.properties["a"] = 3.0f;
  MaterialID id = pool.add(std::move(material));

  nlohmann::json json;
  JsonWriteReflector writer(json);
  REQUIRE(pool.save_material(writer, id).is_ok());

  REQUIRE(json["properties"].size() == 3);
  CHECK(json["properties"][0]["name"] == "a");
  CHECK(json["properties"][1]["name"] == "b");
  CHECK(json["properties"][2]["name"] == "c");
}
