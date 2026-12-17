#pragma once

#include <string>

namespace mole {

/**
 * @brief Switches the open scene for actions. Requests are made between frames (from actions) and only queue the switch,
 * so the current scene session stays alive until the start of the next update(); a failed load keeps the current scene.
 */
class ISceneSwitcher {
public:
  virtual ~ISceneSwitcher() = default;

  /** @brief Queues a switch to the scene file at path, relative to project://assets/; replaces an earlier pending request. */
  virtual void request_scene_load(std::string path) = 0;
};

} // mole
