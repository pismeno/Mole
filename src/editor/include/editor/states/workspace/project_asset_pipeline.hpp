#pragma once

#include <memory>

#include "editor/editor_context.hpp"
#include "editor/file_watcher.hpp"
#include "utils/result.hpp"

namespace mole {

class FileWatcher;
class IOpenDocuments;
class Project;
class ProjectAssets;
class IFileSystem;
class Logger;
class ProcessOrchestrator;
class AssetManager;
class MaterialPool;
struct EditorContext;

class ProjectAssetPipeline {
public:
  ~ProjectAssetPipeline();

  void update();

  static Result<std::unique_ptr<ProjectAssetPipeline>> create(const EditorContext& context, Project* project, ProjectAssets* project_assets, IOpenDocuments* open_documents);
private:
  explicit ProjectAssetPipeline(const EditorContext& context, Project* project, ProjectAssets* project_assets, IOpenDocuments* open_documents);

  std::unique_ptr<FileWatcher> assets_file_watcher;

  Project* project;
  ProjectAssets* project_assets;
  IOpenDocuments* open_documents;

  IFileSystem* file_system;
  Logger* logger;
  ProcessOrchestrator* process_orchestrator;
  AssetManager* asset_manager;
  MaterialPool* material_pool;
};

} // mole
