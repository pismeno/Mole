#include <utility>

#include <doctest/doctest.h>

#include "rendering/material_shader_layout.hpp"
#include "rendering/material_shader_layout_reflector.hpp"
#include "resources/asset_types.hpp"

using namespace mole;

// SPIRV-Cross aborts the process on malformed SPIR-V, so the fallbacks must be valid modules: a missing shader
// resolves to them, and the renderer reflects them like any other shader.
TEST_CASE("MaterialShaderLayoutReflector: the fallback shaders are valid SPIR-V") {
  MaterialShaderLayoutReflector reflector;

  SUBCASE("the fragment fallback reflects to an empty layout, since it reads no material block") {
    const FragmentShaderAsset& shader = FragmentShaderAsset::FALLBACK;
    auto r_layout = reflector.reflect(shader.as_32bit_words(), shader.get_size_bytes());
    REQUIRE(r_layout.is_ok());
    MaterialShaderLayout layout = std::move(r_layout).value();
    CHECK(layout.total_size == 0);
    CHECK(layout.properties.empty());
  }

  SUBCASE("the vertex fallback reflects") {
    const VertexShaderAsset& shader = VertexShaderAsset::FALLBACK;
    // Only parsing matters here: the result depends on whether the fallback declares a material block
    (void)reflector.reflect(shader.as_32bit_words(), shader.get_size_bytes());
  }
}
