#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <doctest/doctest.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "rendering/bindless_texture_registry.hpp"
#include "rendering/material_packer.hpp"
#include "rendering/material_shader_layout.hpp"
#include "rendering/packed_material.hpp"
#include "rendering/rendering_context.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "resources/material.hpp"
#include "resources/resources_context.hpp"

namespace mole {

namespace {

/** @brief Wires the minimal contexts a MaterialPacker reads (bindless registry + logger). */
struct PackerFixture {
  Logger logger;
  BindlessTextureRegistry registry;
  OSContext os_context{
    .file_system = nullptr,
    .logger = &logger
  };
  ResourcesContext resources_context{
    .os_context = &os_context,
    .asset_manager = nullptr,
    .material_pool = nullptr
  };
  RenderingContext context{
    .resources_context = &resources_context,
    .material_shader_layout_reflector = nullptr,
    .material_shader_layout_registry = nullptr,
    .bindless_texture_registry = &registry,
    .material_packer = nullptr,
    .packed_material_cache = nullptr,
    .renderer = nullptr
  };
};

bool all_zero(const std::vector<std::byte>& bytes, size_t begin, size_t end) {
  return std::all_of(bytes.begin() + begin, bytes.begin() + end, [](std::byte b) { return b == std::byte{0}; });
}

} // anonymous

TEST_CASE("MaterialPacker serializes properties to correct byte offsets") {
  PackerFixture fixture;
  MaterialPacker baker(fixture.context);

  // Define a strict layout mapping
  MaterialShaderLayout layout;
  layout.properties["albedo"] = {0, 12};        // vec3 (12 bytes)
  layout.properties["roughness"] = {12, 4};     // float (4 bytes)
  layout.properties["albedo_map"] = {16, 4};    // bindless index (uint32_t, 4 bytes)
  layout.total_size = 20;

  // Setup the material with expected data
  Material material;
  material.properties["albedo"] = glm::vec3(1.0f, 0.5f, 0.25f);
  material.properties["roughness"] = 0.8f;

  AssetHandle<ImageAsset> dummy_texture;
  material.properties["albedo_map"] = dummy_texture;

  uint32_t expected_texture_index = fixture.registry.get_index(dummy_texture);

  PackedMaterial packed_material = baker.pack(material, layout);
  std::vector<std::byte> baked_bytes = packed_material.data;

  REQUIRE(baked_bytes.size() == layout.total_size);

  auto read_from_bytes = [&baked_bytes]<typename T>(size_t offset) {
    T value;
    std::memcpy(&value, baked_bytes.data() + offset, sizeof(T));
    return value;
  };

  auto out_albedo = read_from_bytes.operator()<glm::vec3>(0);
  CHECK(out_albedo.x == doctest::Approx(1.0f));
  CHECK(out_albedo.y == doctest::Approx(0.5f));
  CHECK(out_albedo.z == doctest::Approx(0.25f));

  auto out_roughness = read_from_bytes.operator()<float>(12);
  CHECK(out_roughness == doctest::Approx(0.8f));

  auto out_texture_index = read_from_bytes.operator()<uint32_t>(16);
  CHECK(out_texture_index == expected_texture_index);
}

TEST_CASE("MaterialPacker handles missing properties safely") {
  PackerFixture fixture;
  MaterialPacker baker(fixture.context);

  MaterialShaderLayout layout;
  layout.properties["missing_color"] = {0, 16};   // vec4
  layout.total_size = 16;

  Material material;  // Empty material

  PackedMaterial packed_material = baker.pack(material, layout);
  std::vector<std::byte> baked_bytes = packed_material.data;

  REQUIRE(baked_bytes.size() == 16);

  uint32_t zero_check = 0;
  std::memcpy(&zero_check, baked_bytes.data(), sizeof(uint32_t));
  CHECK(zero_check == 0);
}

TEST_CASE("MaterialPacker skips a property larger than its slot") {
  PackerFixture fixture;
  MaterialPacker baker(fixture.context);

  MaterialShaderLayout layout;
  layout.properties["uv_scale"] = {0, 8};   // vec2
  layout.properties["roughness"] = {8, 4};  // float
  layout.total_size = 16;

  Material material;
  material.properties["uv_scale"] = glm::vec2(2.0f, 3.0f);
  material.properties["roughness"] = glm::vec4(1.0f); // 16 bytes into a 4-byte slot: would overflow the buffer

  std::vector<std::byte> baked_bytes = baker.pack(material, layout).data;

  REQUIRE(baked_bytes.size() == 16);
  CHECK(all_zero(baked_bytes, 8, 16));

  glm::vec2 out_uv_scale;
  std::memcpy(&out_uv_scale, baked_bytes.data(), sizeof(glm::vec2));
  CHECK(out_uv_scale.x == doctest::Approx(2.0f));
  CHECK(out_uv_scale.y == doctest::Approx(3.0f));
}

TEST_CASE("MaterialPacker skips a property smaller than its slot") {
  PackerFixture fixture;
  MaterialPacker baker(fixture.context);

  MaterialShaderLayout layout;
  layout.properties["tint"] = {0, 16}; // vec4
  layout.total_size = 16;

  Material material;
  material.properties["tint"] = 1.0f;

  std::vector<std::byte> baked_bytes = baker.pack(material, layout).data;

  REQUIRE(baked_bytes.size() == 16);
  CHECK(all_zero(baked_bytes, 0, 16));
}

TEST_CASE("MaterialPacker skips a texture in a non-4-byte slot") {
  PackerFixture fixture;
  MaterialPacker baker(fixture.context);

  MaterialShaderLayout layout;
  layout.properties["albedo_map"] = {0, 16}; // vec4 slot
  layout.total_size = 16;

  AssetHandle<ImageAsset> texture;
  Material material;
  material.properties["albedo_map"] = texture;

  std::vector<std::byte> baked_bytes = baker.pack(material, layout).data;

  REQUIRE(baked_bytes.size() == 16);
  CHECK(all_zero(baked_bytes, 0, 16));
  // A null handle would get bindless index 0, so the zero bytes alone don't prove the skip: the texture must not have
  // been registered at all
  CHECK_FALSE(fixture.registry.get_existing_index(texture.get_packed_id()).is_ok());
}

} // mole
