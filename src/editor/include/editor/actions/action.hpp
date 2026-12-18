#pragma once

#include <string_view>

#include "node_system/node_types.hpp"
#include "resources/asset_types.hpp"
#include "utils/result.hpp"

namespace mole {

class CommandHistory;
class CommandTimeline;
class IDocumentOpener;
class IWorkspaceModals;
class ProjectAssets;
struct EditorContext;
struct SceneContext;

/**
 * @brief Everything an action may use, built by the caller for each queue_action call. The registry copies the target
 * fields into its queue and rebuilds the context when the action runs. Target fields default to "none"; actions read
 * only the fields they need.
 */
struct ActionContext {
  const EditorContext& editor_context;
  /** @brief Assets of the open project. */
  ProjectAssets* project_assets;
  /** @brief The open scene, nullptr for scene-independent callers (e.g. the asset browser). Scene actions check it in enabled. */
  const SceneContext* scene_context = nullptr;
  /** @brief Orders the undo histories, nullptr for callers without undo/redo. Edit actions check it in enabled. */
  CommandTimeline* command_timeline = nullptr;
  /** @brief Undo history of asset file operations, nullptr for callers without them. Asset rename/delete check it in enabled. */
  CommandHistory* asset_history = nullptr;
  /** @brief Workspace modals, nullptr for callers without them. Actions that open a modal (asset.rename) check it in enabled. */
  IWorkspaceModals* workspace_modals = nullptr;
  /** @brief Opens scenes and materials in editor tabs, nullptr for callers that can't. Open actions check it in enabled. */
  IDocumentOpener* document_opener = nullptr;
  /** @brief Node the action acts on, NodeID::INVALID if none. */
  NodeID node = NodeID::INVALID;
  /** @brief Asset file or folder the action acts on, relative to project://assets/, empty if none. Owned by the caller during queue_action; the registry copies it. */
  std::string_view asset_path;
  /** @brief AssetRef the action acts on */
  AssetRef asset{};
};

/** @brief One editor action. run is only called when enabled returned true for the same context. */
struct Action {
  std::string_view id;      // stable, e.g. "node.delete"; always one of the *_actions.hpp constants
  std::string_view label;   // display name for future menus/palette
  bool (*enabled)(const ActionContext&);
  Result<void> (*run)(const ActionContext&);
};

} // mole
