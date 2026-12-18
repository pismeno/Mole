#include "editor/states/workspace/commands/delete_asset_command.hpp"

#include <string>
#include <utility>

#include "editor/states/workspace/project_assets.hpp"
#include "utils/result.hpp"

namespace mole {

DeleteAssetCommand::DeleteAssetCommand(ProjectAssets* project_assets, std::string path) :
  path(std::move(path)),
  project_assets(project_assets) {}

DeleteAssetCommand::~DeleteAssetCommand() {
  if (!trash_path.empty()) project_assets->purge_from_trash(trash_path);
}

Result<void> DeleteAssetCommand::execute() {
  MOLE_TRY_ASSIGN(trash_path, project_assets->move_to_trash(path));
  project_assets->refresh_asset_tree();
  return mole::ok();
}

Result<void> DeleteAssetCommand::undo() {
  MOLE_TRY(project_assets->restore_from_trash(trash_path, path));
  trash_path.clear();
  project_assets->refresh_asset_tree();
  return mole::ok();
}

} // mole
