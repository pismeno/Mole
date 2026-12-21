#pragma once

#include <vector>

#include "resources/render_commands.hpp"
#include "utils/result.hpp"

namespace mole {

class Scene;

class RenderGatherer {
public:
  explicit RenderGatherer() = default;

  /**
   * @brief Generates render commands for the given scene.
   * @param scene reference to the scene
   * @return one command per visible drawable; fails when the scene type lacks a drawable or transform manager
   */
  Result<std::vector<RenderQuadCommand>> gather_render_commands(const Scene& scene);
};

} // mole
