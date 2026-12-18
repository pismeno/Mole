#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "editor/actions/action.hpp"
#include "node_system/node_types.hpp"
#include "utils/result.hpp"
#include "utils/string_hash.hpp"

namespace mole {

class CommandHistory;
class CommandTimeline;
class IDocumentOpener;
class IWorkspaceModals;
class Logger;
class ProjectAssets;
struct EditorContext;
struct SceneContext;

/**
 * @brief Editor-wide table of named actions. Menus and shortcuts trigger them by id (the *_actions.hpp constants)
 * instead of calling the underlying systems directly. queue_action never runs anything: it copies the request into a
 * per-frame queue of owned entries, and run_queued_actions runs them between frames, outside the ImGui frame.
 * Holds no session state beyond that queue.
 */
class ActionRegistry {
public:
  /** @brief Creates the registry with every built-in action table; fails on a duplicate id. */
  static Result<std::unique_ptr<ActionRegistry>> create(const EditorContext& context);

  /** @brief Looks up an action by id; an unknown id is a failure. */
  [[nodiscard]] Result<std::reference_wrapper<const Action>> find(std::string_view id) const;

  /** @brief Whether the action may run in this context. An unknown id is simply false. */
  [[nodiscard]] bool is_action_enabled(std::string_view id, const ActionContext& context) const;

  /**
   * @brief Queues the action if it is enabled in this context; a disabled action is a no-op (like a greyed-out item).
   * The target fields are copied, so the context only has to live for this call. An unknown id is a failure.
   */
  Result<void> queue_action(std::string_view id, const ActionContext& context);

  /**
   * @brief Runs the queued actions in order and logs each failure. Call between frames only (see Editor::run).
   * Actions queued while this runs wait for the next call.
   */
  void run_queued_actions();

private:
  /** @brief An owned copy of one queue_action request. */
  struct QueuedAction {
    std::string asset_path;
    NodeID node;
    AssetRef asset;
    std::string_view id; // views the static action table, never the caller's string
    const EditorContext* editor_context;
    ProjectAssets* project_assets;
    const SceneContext* scene_context;
    CommandTimeline* command_timeline;
    CommandHistory* asset_history;
    IWorkspaceModals* workspace_modals;
    IDocumentOpener* document_opener;
  };

  explicit ActionRegistry(const EditorContext& context);

  Result<void> register_actions(std::span<const Action> table);
  /** @brief Runs the action if it is (still) enabled in this context; a disabled action is a no-op. */
  Result<void> run_action(std::string_view id, const ActionContext& context) const;

  // Keys view the ids of the static action tables, so they never dangle
  std::unordered_map<std::string_view, Action, StringHash, std::equal_to<>> actions;
  std::vector<QueuedAction> queued_actions;

  Logger* logger;
};

} // mole
