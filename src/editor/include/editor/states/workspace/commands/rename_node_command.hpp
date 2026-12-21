#pragma once

#include "editor/states/workspace/icommand.hpp"

#include <string>

#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Scene;

/** @brief Undoable change of a node's NameManager name. Fails if the node no longer exists or has no name. */
class RenameNodeCommand : public ICommand {
public:
  explicit RenameNodeCommand(Scene* scene, UUID node_uuid, std::string old_name, std::string new_name);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  Result<void> apply(const std::string& name);

  UUID node_uuid;
  std::string old_name;
  std::string new_name;

  Scene* scene;
};

} // mole
