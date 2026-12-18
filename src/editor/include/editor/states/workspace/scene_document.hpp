#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "utils/result.hpp"
#include "utils/uuid.hpp"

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

  /**
   * @brief Writes the scene to its source file. Refuses when the path no longer resolves to this scene's UUID (renamed,
   * moved or deleted while open), so it never creates a file without a .meta.
   */
  Result<void> save() const;

  /** @brief Resolves the scene's UUID and instantiates the scene from its cooked asset. */
  static Result<std::unique_ptr<SceneDocument>> create(const EditorContext& context, std::string scene_asset_path, ProjectAssets* project_assets);
private:
  explicit SceneDocument(const EditorContext& context, ProjectAssets* project_assets);

  std::unique_ptr<Scene> scene;
  std::string relative_asset_path;
  UUID uuid{};

  ProjectAssets* project_assets;
  SceneFactory* scene_factory;
};

} // mole
