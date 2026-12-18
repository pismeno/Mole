#pragma once

#include "editor/states/workspace/icommand.hpp"

#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Scene;

/**
 * @brief Undoable move of a node (with its subtree) to a new parent. A nil parent UUID means the scene root.
 * @note Undo restores the old parent but appends the node as its last child, so the sibling order is not restored.
 */
class ReparentNodeCommand : public ICommand {
public:
  explicit ReparentNodeCommand(Scene* scene, UUID node_uuid, UUID old_parent_uuid, UUID new_parent_uuid);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  Result<void> apply(UUID parent_uuid);

  UUID node_uuid;
  UUID old_parent_uuid;
  UUID new_parent_uuid;

  Scene* scene;
};

} // mole
