#include "editor/states/workspace/project_asset_pipeline.hpp"

#include <memory>
#include <utility>

#include "editor/states/workspace/asset_tree.hpp"
#include "editor/states/workspace/iopen_documents.hpp"
#include "editor/editor_context.hpp"
#include "editor/file_watcher.hpp"
#include "editor/project.hpp"
#include "editor/states/workspace/project_assets.hpp"
#include "editor/process_orchestrator.hpp"
#include "osal/os_context.hpp"
#include "osal/ifile_system.hpp"
#include "osal/logger.hpp"
#include "resources/asset_manager.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/result.hpp"

namespace mole {

ProjectAssetPipeline::ProjectAssetPipeline(const EditorContext& context, Project* project, ProjectAssets* project_assets, IOpenDocuments* open_documents) :
  project(project),
  project_assets(project_assets),
  open_documents(open_documents),
  file_system(context.os_context->file_system),
  logger(context.os_context->logger),
  process_orchestrator(context.process_orchestrator),
  asset_manager(context.resources_context->asset_manager),
  material_pool(context.resources_context->material_pool) {};
ProjectAssetPipeline::~ProjectAssetPipeline() { process_orchestrator->flush_and_wait(); };

Result<std::unique_ptr<ProjectAssetPipeline>> ProjectAssetPipeline::create(const EditorContext& context, Project* project, ProjectAssets* project_assets, IOpenDocuments* open_documents) {
  auto project_asset_pipeline = std::unique_ptr<ProjectAssetPipeline>(new ProjectAssetPipeline(context, project, project_assets, open_documents));

  MOLE_TRY_ASSIGN(project_asset_pipeline->assets_file_watcher, FileWatcher::create("project://assets/", context));

  return std::move(project_asset_pipeline);
}

void ProjectAssetPipeline::update() {
  auto fw_events = assets_file_watcher->poll_events();
  // ONLY start the process if files actually changed
  if (fw_events.empty()) return;

  // Get the root location of the project to calculate relative paths
  std::filesystem::path project_root = project->get_location();
  std::filesystem::path assets_root = project_root / "assets"; // Compare against the assets folder\

  auto r_python_path = file_system->resolve("exe://python/python.exe");
  if (!r_python_path) {
    logger->error(r_python_path.failure(), "Failed to resolve python interpreter");
    return;
  }

  auto r_meta_script = file_system->resolve("exe://tools/gen_asset_meta_files.py");
  if (!r_meta_script) {
    logger->error(r_meta_script.failure(), "Failed to resolve gen_asset_meta_files.py");
    return;
  }

  auto r_cook_script = file_system->resolve("exe://tools/cook_assets.py");
  if (!r_cook_script) {
    logger->error(r_cook_script.failure(), "Failed to resolve cook_assets.py");
    return;
  }

  auto r_resolve_cache = file_system->resolve("assets://");
  assert(r_resolve_cache && "Failed to resolve assets cache, which shouldve been mounted when creating WorkspaceState");
  std::filesystem::path cache_path = r_resolve_cache.value();

  std::vector<std::string> meta_files_command = {r_python_path.value().generic_string(), r_meta_script.value().generic_string()};
  std::vector<std::string> cook_command = {r_python_path.value().generic_string(), r_cook_script.value().generic_string(), cache_path.string()};

  bool files_added = false;
  std::vector<std::string> cooked_relative_paths;

  for (const auto& fw_event : fw_events) {
    // Directory changes only affect the asset tree, which is rebuilt after this loop
    if (fw_event.path_type == EFileWatchPathType::DIRECTORY) continue;
    // Renames also only refresh the tree via the rebuild below; moving the .meta along with the file is a known gap
    if (fw_event.type == EFileWatchEventType::Renamed) continue;
    if (fw_event.path.extension() == ".meta") continue;

    // 1. Strip the absolute path down to just the filename/subfolders (e.g., test.txt)
    std::filesystem::path rel_path = std::filesystem::relative(fw_event.path, assets_root);

    // 2. ProjectAssets and the asset tree use paths relative to project://assets/
    std::string path_for_uuids = rel_path.generic_string();

    if (fw_event.type == EFileWatchEventType::Deleted) {
      auto r_remove = project_assets->remove(path_for_uuids);
      if (!r_remove) {
        logger->error(r_remove.failure(), "Failed to remove asset {}", path_for_uuids);
      }
      continue;
    }

    meta_files_command.push_back(fw_event.path.string());
    cook_command.push_back(fw_event.path.string());

    cooked_relative_paths.push_back(path_for_uuids);
    files_added = true;
  }

  if (auto r_rebuild = project_assets->rebuild_asset_tree(); !r_rebuild) {
    logger->error(r_rebuild.failure(), "Failed to rebuild asset tree");
  }

  if (files_added) {
    // Capture cooked_relative_paths by value so the async callbacks can safely access it later
    auto r_gen_meta_files_process = process_orchestrator->spawn(meta_files_command, [this, cook_command, cooked_relative_paths] {
      auto r_cook_assets_process = process_orchestrator->spawn(cook_command, [this, cooked_relative_paths] {
        // Rebuild first so the tree picks up the .meta files gen_asset_meta_files.py just wrote
        if (auto r_rebuild = project_assets->rebuild_asset_tree(); !r_rebuild) {
          logger->error(r_rebuild.failure(), "Failed to rebuild asset tree");
        }
        const AssetTree& tree = project_assets->get_tree();

        // Loop through the paths for the assets we just cooked
        for (const std::string& rel_path : cooked_relative_paths) {
          uint32_t file = tree.find_file(rel_path);
          if (file == AssetTree::INVALID_INDEX || tree.files[file].state != EAssetFileState::META_READY) {
            logger->error("Failed to get cooked assets for {}: no valid .meta file", rel_path);
            continue;
          }

          for (const AssetRef& cooked : tree.cooked_of(file)) {
            const UUID& uuid = cooked.uuid;
            if (!asset_manager->contains(uuid, cooked.type)) continue;
            auto r_reload = asset_manager->reload(uuid);
            if (!r_reload) {
              logger->error(r_reload.failure(), "Failed to reload asset {} ({})", rel_path, uuid.to_string());
            } else {
              logger->info("Reloaded asset {}", uuid.to_string());
              // The material editor owns the pool entry of the material it has open, and its own auto-saves come back
              // through here: reloading would loop (reload, version bump, save, cook) and could overwrite edits made after
              // the save. Not logged, it fires on every auto-save
              if (material_pool->is_valid(uuid) && !open_documents->is_material_open(uuid)) {
                auto r_reload_mat = material_pool->reload_from_source(uuid);
                if (r_reload_mat) {
                  logger->info("Reloaded material {}", uuid.to_string());
                } else {
                  logger->error(r_reload_mat.failure(), "Failed to reload material {} ({})", rel_path, uuid.to_string());
                }
              }
            }
          }
        }
      });
      if (!r_cook_assets_process) {
        logger->error(r_cook_assets_process.failure(), "Failed to start cook_assets_process");
      }
    });
    if (!r_gen_meta_files_process) {
      logger->error(r_gen_meta_files_process.failure(), "Failed to start gen_meta_files_process");
    }
  }
}

} // mole
