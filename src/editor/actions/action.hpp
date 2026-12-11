#pragma once

#include <string_view>

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

struct SceneContext;

/**
 * @brief Everything an action may use, built by the caller for each call and never stored by the registry.
 * Target fields default to "none"; actions read only the fields they need.
 */
struct ActionContext {
  const SceneContext& scene_context;
  /** @brief Node the action acts on, NodeID::INVALID if none. */
  NodeID node = NodeID::INVALID;
};

/** @brief One editor action. run is only called when enabled returned true for the same context. */
struct Action {
  std::string_view id;      // stable, e.g. "node.delete"; always one of the *_actions.hpp constants
  std::string_view label;   // display name for future menus/palette
  bool (*enabled)(const ActionContext&);
  Result<void> (*run)(const ActionContext&);
};

} // mole
