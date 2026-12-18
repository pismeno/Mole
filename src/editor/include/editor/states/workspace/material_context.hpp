#pragma once

namespace mole {

class CommandHistory;
class MaterialDocument;

/**
 * @brief Non-owning view of a MaterialSession, for material panels. Edits go through command_history as
 * EditMaterialCommands; live previews during a drag may call MaterialPool::set_property directly.
 */
struct MaterialContext {
  MaterialDocument* material_document;
  CommandHistory* command_history;
};

} // mole
