#pragma once

#include "editor/states/workspace/icommand.hpp"

#include <string>

#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Scene;

/**
 * @brief Undoable creation of a node with a fixed UUID. A nil parent UUID means the scene root.
 * The UUID is chosen by the caller, so redo recreates the same node and later commands referring to it keep working.
 * @note Redo recreates the node with default manager data; later edit commands restore their own changes on redo.
 */
class CreateNodeCommand : public ICommand {
public:
  explicit CreateNodeCommand(Scene* scene, UUID node_uuid, UUID parent_uuid, std::string node_type);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  UUID node_uuid;
  UUID parent_uuid;
  std::string node_type;

  Scene* scene;
};

} // mole
