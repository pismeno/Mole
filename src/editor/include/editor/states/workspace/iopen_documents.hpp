#pragma once

#include "utils/uuid.hpp"

namespace mole {

/** @brief Tells the asset pipeline which documents are open in an editor tab and therefore owned by it. */
class IOpenDocuments {
public:
  virtual ~IOpenDocuments() = default;

  /** @brief Whether the material with this UUID is open in the material editor, which then owns its pool entry. */
  [[nodiscard]] virtual bool is_material_open(UUID uuid) const = 0;
};

} // mole
