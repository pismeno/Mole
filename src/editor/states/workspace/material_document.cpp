#include "editor/states/workspace/material_document.hpp"

#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "editor/editor_context.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"

namespace mole {

MaterialDocument::MaterialDocument(const EditorContext& context, ProjectAssets* project_assets, std::string relative_asset_path) :
  relative_asset_path(std::move(relative_asset_path)),
  project_assets(project_assets),
  asset_manager(context.resources_context->asset_manager),
  material_pool(context.resources_context->material_pool) {}

MaterialDocument::~MaterialDocument() = default;

Result<std::unique_ptr<MaterialDocument>> MaterialDocument::create(const EditorContext& context, std::string material_asset_path, ProjectAssets* project_assets) {
  std::unique_ptr<MaterialDocument> document(new MaterialDocument(context, project_assets, std::move(material_asset_path)));
  const std::string& path = document->relative_asset_path;

  MOLE_TRY_ASSIGN(document->uuid, project_assets->resolve<MaterialAsset>(path));
  MOLE_TRY_ASSIGN(AssetHandle<MaterialAsset> asset, document->asset_manager->acquire<MaterialAsset>(document->uuid), "material {}", path);
  // A missing cooked asset resolves to MaterialAsset::FALLBACK (an empty material), which the auto-save would write over
  // the real source file
  if (!asset.is_valid()) {
    return mole::fail(std::format("Material {} has no cooked asset ({})", path, document->uuid.to_string()));
  }
  // Reuses the scene's entry if there is one. The handle isn't kept: the pool entry holds it as its source asset
  MOLE_TRY_ASSIGN(document->material_id, document->material_pool->add(asset), "material {}", path);

  return std::move(document);
}

std::string_view MaterialDocument::get_relative_asset_path() const {
  return relative_asset_path;
}

UUID MaterialDocument::get_uuid() const {
  return uuid;
}

MaterialID MaterialDocument::get_material_id() const {
  return material_id;
}

Result<void> MaterialDocument::save() const {
  // A rename or delete in the asset browser while the tab is open must never write a new file without a .meta
  MOLE_TRY_ASSIGN(UUID current_uuid, project_assets->resolve<MaterialAsset>(relative_asset_path), "material {}", relative_asset_path);
  if (current_uuid != uuid) {
    return mole::fail(std::format("Material {} was moved or deleted; not saving", relative_asset_path));
  }

  nlohmann::json json;
  JsonWriteReflector writer(json);
  MOLE_TRY(material_pool->save_material(writer, material_id), "material {}", relative_asset_path);
  // replace instead of the default strict handler, which throws on invalid UTF-8
  std::string text = json.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
  MOLE_TRY(project_assets->write_bytes(relative_asset_path, {text.begin(), text.end()}));

  return mole::ok();
}

} // mole
