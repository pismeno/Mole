#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "utils/result.hpp"

namespace mole {

struct EditorContext;
class Scene;
class ProjectAssets;
class SceneFactory;

class SceneDocument {
public:
  ~SceneDocument();

  /** @brief asset path that originates in 'project://assets/' excluding that root */
  [[nodiscard]] std::string_view get_relative_asset_path() const;
  [[nodiscard]] Scene& get_scene();
  Result<void> save() const;

  static Result<std::unique_ptr<SceneDocument>> create(const EditorContext& context, std::string scene_asset_path, ProjectAssets* project_assets);
private:
  explicit SceneDocument(const EditorContext& context, ProjectAssets* project_assets);

  std::unique_ptr<Scene> scene;
  std::string relative_asset_path;

  ProjectAssets* project_assets;
  SceneFactory* scene_factory;
};

} // mole
