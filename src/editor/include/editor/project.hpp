#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "utils/result.hpp"

namespace mole {

class IFileSystem;

struct ProjectOptions {
  std::string name;
  std::filesystem::path location;
};

class Project {
 public:
  ~Project() = default;

  inline const std::string_view get_name() const { return name; }
  inline const std::filesystem::path& get_location() const { return location; }

  /**
   * @brief Scene opened when the project loads, as a path relative to project://assets/
   */
  [[nodiscard]] const std::string& get_bootstrap_scene_asset_path() const;

  /**
   * @brief Creates a new project in an empty directory (created, with any missing parents, if it doesn't exist yet):
   * writes mole_project.json, creates assets/ and cache/,
   * copies the default node/scene definitions from editor:// into the project root, and copies the default scene
   * (editor://scene.scene.json) into assets/ as the bootstrap scene.
   */
  static Result<std::unique_ptr<Project>> create(const ProjectOptions& options, IFileSystem* file_system);

  /**
   * @brief Loads a project from mole_project.json in `location`. Requires node_definitions.json and
   * scene_definitions.json next to it. The bootstrap scene is not checked.
   */
  static Result<std::unique_ptr<Project>> load(std::filesystem::path location);
 private:
  explicit Project(std::string name, std::filesystem::path location, std::string bootstrap_scene);

  std::string name;
  std::filesystem::path location;
  std::string bootstrap_scene;
};

} // mole
