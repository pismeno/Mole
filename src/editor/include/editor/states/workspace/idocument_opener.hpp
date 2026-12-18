#pragma once

#include <string>

namespace mole {

/**
 * @brief Opens documents (scenes, materials) in editor tabs for actions. Requests are made between frames (from actions)
 * and only queue the open, so the current tab stays alive until the start of the next update(); a failed open keeps the
 * current tab.
 */
class IDocumentOpener {
public:
  virtual ~IDocumentOpener() = default;

  /** @brief Queues a switch to the scene file at path, relative to project://assets/; replaces an earlier pending request. */
  virtual void request_scene_load(std::string path) = 0;
  /**
   * @brief Queues opening the material file at path (relative to project://assets/) in the material tab, replacing the
   * open material; replaces an earlier pending request.
   */
  virtual void request_material_open(std::string path) = 0;
};

} // mole
