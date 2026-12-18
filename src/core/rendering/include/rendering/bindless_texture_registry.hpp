#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "resources/asset_handle.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

class BindlessTextureRegistry {
public:
  /**
   * @brief Bindless slot reserved for the default texture (ImageAsset::FALLBACK), which the renderer uploads once and
   * never frees. A packed material starts zeroed, so a texture slot the material doesn't set reads this index.
   * get_index never hands it out.
   */
  static constexpr uint32_t DEFAULT_TEXTURE_INDEX = 0;

  explicit BindlessTextureRegistry() = default;
  ~BindlessTextureRegistry() = default;

  /**
   * @brief Get the bindless index for the given texture. If the texture doesn't have an index it allocates a new one for it,
   * and creates a pending texture upload for it.
   */
  uint32_t get_index(const AssetHandle<ImageAsset>& texture);

  Result<uint32_t> get_existing_index(uint64_t texture_id) const;
  [[nodiscard]] Result<uint32_t> get_existing_index(const AssetHandle<ImageAsset>& texture) const;

  /**
   * @brief Free the bindless index for the given texture.
   */
  void free_index(uint64_t texture_id);

  /**
   * @brief Get all pending texture uploads.
   */
  [[nodiscard]] std::vector<AssetHandle<ImageAsset>> get_pending_texture_uploads() const;

  /**
   * @brief Clear all pending texture uploads. Should be done after resolving all pending texture uploads.
   */
  void clear_pending_texture_uploads();
private:
  uint32_t allocate_index(const AssetHandle<ImageAsset>& texture);

  std::unordered_map<uint64_t, uint32_t> bindless_indices;
  std::vector<uint32_t> recycled_indices;
  uint32_t next_unused_index{DEFAULT_TEXTURE_INDEX + 1};

  std::unordered_map<uint64_t, AssetHandle<ImageAsset>> pending_texture_uploads;
};

} // mole
