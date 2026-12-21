#pragma once

#include <vector>

#include "resources/material_types.hpp"
#include "utils/result.hpp"

namespace mole {

class Scene;

class MaterialGatherer {
public:
  explicit MaterialGatherer() = default;

  /**
   * @brief Gathers all used MaterialIDs in the scene
   * @return the distinct material IDs; fails when the scene type lacks a drawable manager
   */
  Result<std::vector<MaterialID>> gather_material_ids(const Scene& scene);
};

} // mole
