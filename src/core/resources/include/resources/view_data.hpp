#pragma once

#include <glm/glm.hpp>

namespace mole {

/**
 * @brief Contains view and projection matrices. Can be used as a camera.
 */
struct alignas(16) ViewData {
  glm::mat4 view;
  glm::mat4 projection;

  /// ViewProjection = View * Projection
  glm::mat4 view_projection;
};

} // mole
