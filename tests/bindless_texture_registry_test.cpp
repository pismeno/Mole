#include <cstdint>

#include <doctest/doctest.h>

#include "rendering/bindless_texture_registry.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"

using namespace mole;

TEST_CASE("BindlessTextureRegistry never hands out the default texture index") {
  BindlessTextureRegistry registry;
  AssetHandle<ImageAsset> texture;

  uint32_t index = registry.get_index(texture);
  CHECK(index != BindlessTextureRegistry::DEFAULT_TEXTURE_INDEX);
  CHECK(registry.get_existing_index(texture).value() == index);
  CHECK(registry.get_pending_texture_uploads().size() == 1);

  SUBCASE("a recycled index is still not the default one") {
    registry.free_index(texture.get_packed_id());
    CHECK_FALSE(registry.get_existing_index(texture).is_ok());

    uint32_t recycled = registry.get_index(texture);
    CHECK(recycled == index);
    CHECK(recycled != BindlessTextureRegistry::DEFAULT_TEXTURE_INDEX);
  }

  SUBCASE("freeing an unknown texture leaves the registry unchanged") {
    registry.free_index(0);
    CHECK(registry.get_existing_index(texture).value() == index);
  }
}
