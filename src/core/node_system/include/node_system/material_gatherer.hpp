#pragma once

#include <vector>

#include "resources/material_types.hpp"

namespace mole {

class Scene;

class MaterialGatherer {
public:
  explicit MaterialGatherer() = default;

  /**
   * @brief Gathers all used MaterialIDs in the scene
   */
  std::vector<MaterialID> gather_material_ids(Scene& scene);
};

} // mole
