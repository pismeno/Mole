#pragma once

#include "editor/states/workspace/icommand.hpp"

#include <string>

#include "utils/result.hpp"

namespace mole {

class ProjectAssets;

/**
 * @brief Undoable delete of an asset source file (with its `.meta` and cooked assets) or folder. Execute moves it to
 * the project's trash and undo moves it back, so references keep their UUIDs. It is only deleted for good when the
 * command is destroyed while executed (its history goes away), or when the next project open clears the trash.
 * Refreshes the asset tree after every step.
 */
class DeleteAssetCommand : public ICommand {
public:
  /** @param path File or folder relative to project://assets/. */
  explicit DeleteAssetCommand(ProjectAssets* project_assets, std::string path);
  /** @brief Purges the entry from the trash if it is still there. */
  ~DeleteAssetCommand() override;

  DeleteAssetCommand(const DeleteAssetCommand&) = delete;
  DeleteAssetCommand& operator=(const DeleteAssetCommand&) = delete;

  Result<void> execute() override;
  Result<void> undo() override;

private:
  std::string path;
  /** @brief Where the entry is in the trash while executed, empty otherwise. */
  std::string trash_path;

  ProjectAssets* project_assets;
};

} // mole
