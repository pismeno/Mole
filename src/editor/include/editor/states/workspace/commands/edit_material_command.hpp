#pragma once

#include "editor/states/workspace/icommand.hpp"

#include "resources/material.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class MaterialPool;

/**
 * @brief Undoable edit of one pooled material, stored as whole before/after Material snapshots. The material is looked
 * up by UUID on every execute/undo, so the command survives the pool entry being re-added.
 */
class EditMaterialCommand : public ICommand {
public:
  explicit EditMaterialCommand(MaterialPool* material_pool, UUID material_uuid, Material before, Material after);

  Result<void> execute() override;
  Result<void> undo() override;

private:
  Result<void> apply(const Material& material);

  UUID material_uuid;
  Material before;
  Material after;

  MaterialPool* material_pool;
};

} // mole
