#pragma once

#include "editor/states/workspace/iscene_modals.hpp"

#include <array>
#include <optional>
#include <string>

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
  void request_node_rename(NodeID node_id) override;

  /** @brief Opens the requested modal, then draws the open one. Call once per frame at window level, after the scene panels. */
  Result<void> render();
private:
  Result<void> render_add_node_modal();
  Result<void> render_node_rename_modal();

  std::optional<NodeID> requested_add_node;
  std::optional<NodeID> requested_node_rename;
  /** @brief Parent the open add node modal creates under; NodeID::INVALID is the scene root. */
  NodeID add_node_parent = NodeID::INVALID;
  /** @brief Node the open rename modal renames. */
  NodeID rename_node = NodeID::INVALID;
  /** @brief The node's name when the rename modal opened, shown in its prompt. */
  std::string rename_old_name;
  /** @brief Edit buffer of the rename modal's name field. */
  std::array<char, 256> rename_buffer{};

  Scene* scene;
  NodeOperations* node_operations;
};

} // mole
