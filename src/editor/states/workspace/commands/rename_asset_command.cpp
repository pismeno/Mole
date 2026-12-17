#include "editor/states/workspace/commands/rename_asset_command.hpp"

#include <cstddef>
#include <string>
#include <utility>

#include "editor/states/workspace/project_assets.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

/** @brief Index where the last element of a '/'-separated path starts. */
size_t name_start(const std::string& path) {
  const size_t slash = path.rfind('/');
  return slash == std::string::npos ? 0 : slash + 1;
}

} // anonymous

RenameAssetCommand::RenameAssetCommand(ProjectAssets* project_assets, std::string path, std::string new_name) :
  path(std::move(path)),
  new_name(std::move(new_name)),
  renamed_path(this->path.substr(0, name_start(this->path)) + this->new_name),
  old_name(this->path.substr(name_start(this->path))),
  project_assets(project_assets) {}

Result<void> RenameAssetCommand::execute() {
  MOLE_TRY(project_assets->rename(path, new_name));
  project_assets->refresh_asset_tree();
  return mole::ok();
}

Result<void> RenameAssetCommand::undo() {
  MOLE_TRY(project_assets->rename(renamed_path, old_name));
  project_assets->refresh_asset_tree();
  return mole::ok();
}

} // mole
