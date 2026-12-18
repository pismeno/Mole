#include "editor/states/workspace/scene_document.hpp"

#include <format>
#include <memory>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "editor/editor_context.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "node_system/node_system_context.hpp"
#include "node_system/scene.hpp"
#include "node_system/scene_factory.hpp"
#include "resources/asset_handle.hpp"
#include "resources/asset_manager.hpp"
#include "resources/asset_types.hpp"
#include "resources/resources_context.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

SceneDocument::SceneDocument(const EditorContext& context, ProjectAssets* project_assets) :
  project_assets(project_assets),
  scene_factory(context.node_system_context->scene_factory) {}

SceneDocument::~SceneDocument() = default;

Result<std::unique_ptr<SceneDocument>> SceneDocument::create(const EditorContext& context, std::string scene_asset_path, ProjectAssets* project_assets) {
  std::unique_ptr<SceneDocument> document(new SceneDocument(context, project_assets));
  MOLE_TRY_ASSIGN(document->uuid, project_assets->resolve<SceneAsset>(scene_asset_path));
  MOLE_TRY_ASSIGN(AssetHandle<SceneAsset> scene_asset, context.resources_context->asset_manager->acquire<SceneAsset>(document->uuid), "scene {}", scene_asset_path);
  // A missing cooked asset resolves to SceneAsset::FALLBACK ("{}"), whose empty scene_type fails here, so save() can never overwrite a real file with an empty scene
  MOLE_TRY_ASSIGN(document->scene, document->scene_factory->instantiate_scene(std::move(scene_asset)), "scene {}", scene_asset_path);
  document->relative_asset_path = std::move(scene_asset_path);

  return document;
}

std::string_view SceneDocument::get_relative_asset_path() const {
  return relative_asset_path;
}

Scene& SceneDocument::get_scene() {
  return *scene;
}

Result<void> SceneDocument::save() const {
  // A rename or delete in the asset browser while the scene is open must never write a new file without a .meta
  MOLE_TRY_ASSIGN(UUID current_uuid, project_assets->resolve<SceneAsset>(relative_asset_path), "scene {}", relative_asset_path);
  if (current_uuid != uuid) {
    return mole::fail(std::format("Scene {} was moved or deleted; not saving", relative_asset_path));
  }

  nlohmann::json json;
  JsonWriteReflector writer(json);
  MOLE_TRY(scene_factory->save_scene(writer, *scene), "scene {}", relative_asset_path);
  // replace instead of the default strict handler, which throws on invalid UTF-8
  std::string text = json.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
  MOLE_TRY(project_assets->write_bytes(relative_asset_path, {text.begin(), text.end()}));

  return mole::ok();
}

} // mole
