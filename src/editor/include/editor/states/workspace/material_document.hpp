#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "resources/material_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

struct EditorContext;
class AssetManager;
class MaterialPool;
class ProjectAssets;

/**
 * @brief One material source file open in the material editor. Edits go to the material's shared MaterialPool entry
 * (the one the scene renders with), and save() writes that entry back to the source file. The entry is never destroyed
 * here.
 */
class MaterialDocument {
public:
  ~MaterialDocument();

  /**
   * @brief Opens the material at material_asset_path (relative to project://assets/). Fails when the cooked asset is
   * missing: its fallback is an empty material, which a later save would write over the real file.
   */
  static Result<std::unique_ptr<MaterialDocument>> create(const EditorContext& context, std::string material_asset_path, ProjectAssets* project_assets);

  /** @brief Asset path that originates in 'project://assets/', excluding that root. */
  [[nodiscard]] std::string_view get_relative_asset_path() const;
  [[nodiscard]] UUID get_uuid() const;
  [[nodiscard]] MaterialID get_material_id() const;

  /**
   * @brief Writes the pool entry to the source file. Refuses when the path no longer resolves to this material (renamed
   * or deleted while open), so it never creates a file without a .meta.
   */
  Result<void> save() const;

private:
  explicit MaterialDocument(const EditorContext& context, ProjectAssets* project_assets, std::string relative_asset_path);

  std::string relative_asset_path;
  UUID uuid{};
  MaterialID material_id = MaterialID::INVALID;

  ProjectAssets* project_assets;

  AssetManager* asset_manager;
  MaterialPool* material_pool;
};

} // mole
