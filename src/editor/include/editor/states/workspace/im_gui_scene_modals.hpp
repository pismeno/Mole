#pragma once

#include "editor/states/workspace/iscene_modals.hpp"

#include <optional>

#include "node_system/node_types.hpp"
#include "utils/result.hpp"

namespace mole {

class NodeOperations;
class Scene;
struct SceneContext;

/**
 * @brief ImGui implementation of the scene modals, owned by SceneSession and destroyed with it, so it may keep scene
 * pointers. Each modal is opened by render() in the frame after its request and commits its edit through NodeOperations.
 */
class ImGuiSceneModals : public ISceneModals {
public:
  explicit ImGuiSceneModals(const SceneContext& scene_context);

  void request_add_node(NodeID parent_id) override;

  /** @brief Opens the requested modal, then draws the open one. Call once per frame at window level, after the scene panels. */
  Result<void> render();
private:
  Result<void> render_add_node_modal();

  /** @brief Parent requested since the last render(), opened by it. */
  std::optional<NodeID> requested_add_node;
  /** @brief Parent the open add node modal creates under; NodeID::INVALID is the scene root. */
  NodeID add_node_parent = NodeID::INVALID;

  Scene* scene;
  NodeOperations* node_operations;
};

} // mole
