#include "editor/states/workspace/commands/edit_material_command.hpp"

#include <utility>

#include "resources/material.hpp"
#include "resources/material_pool.hpp"
#include "resources/material_types.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

EditMaterialCommand::EditMaterialCommand(MaterialPool* material_pool, UUID material_uuid, Material before, Material after) :
  material_uuid(material_uuid),
  before(std::move(before)),
  after(std::move(after)),
  material_pool(material_pool) {}

Result<void> EditMaterialCommand::execute() {
  MOLE_TRY(apply(after));
  return mole::ok();
}

Result<void> EditMaterialCommand::undo() {
  MOLE_TRY(apply(before));
  return mole::ok();
}

Result<void> EditMaterialCommand::apply(const Material& material) {
  MOLE_TRY_ASSIGN(MaterialID material_id, material_pool->get_id(material_uuid), "material {}", material_uuid.to_string());
  MOLE_TRY(material_pool->replace(material_id, material), "material {}", material_uuid.to_string());
  return mole::ok();
}

} // mole
