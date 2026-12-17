#pragma once

#include "editor/states/workspace/icommand.hpp"

#include <string>

#include "utils/result.hpp"

namespace mole {

class ProjectAssets;

/**
 * @brief Undoable rename of an asset source file (with its `.meta`, so UUIDs are kept) or folder within its parent
 * folder. Refreshes the asset tree after every step.
 */
class RenameAssetCommand : public ICommand {
public:
  /** @param path File or folder relative to project://assets/. @param new_name Bare new name, see ProjectAssets::rename. */
  explicit RenameAssetCommand(ProjectAssets* project_assets, std::string path, std::string new_name);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  std::string path;
  std::string new_name;
  /** @brief path with its last element replaced by new_name. */
  std::string renamed_path;
  /** @brief Last element of path, the name undo renames back to. */
  std::string old_name;

  ProjectAssets* project_assets;
};

} // mole
