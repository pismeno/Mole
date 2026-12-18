#include "editor/actions/action_registry.hpp"

#include <format>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "editor/actions/action.hpp"
#include "editor/actions/asset_actions.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/actions/scene_actions.hpp"
#include "editor/editor_context.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "utils/result.hpp"

namespace mole {

ActionRegistry::ActionRegistry(const EditorContext& context) :
  logger(context.os_context->logger) {}

Result<std::unique_ptr<ActionRegistry>> ActionRegistry::create(const EditorContext& context) {
  std::unique_ptr<ActionRegistry> registry(new ActionRegistry(context));

  MOLE_TRY(registry->register_actions(get_edit_actions()), "Failed to register edit actions");
  MOLE_TRY(registry->register_actions(get_node_actions()), "Failed to register node actions");
  MOLE_TRY(registry->register_actions(get_scene_actions()), "Failed to register scene actions");
  MOLE_TRY(registry->register_actions(get_asset_actions()), "Failed to register asset actions");

  return std::move(registry);
}

Result<void> ActionRegistry::register_actions(std::span<const Action> table) {
  for (const Action& action : table) {
    if (!actions.emplace(action.id, action).second) return mole::fail(std::format("Duplicate action id '{}'", action.id));
  }
  return mole::ok();
}

Result<std::reference_wrapper<const Action>> ActionRegistry::find(std::string_view id) const {
  auto it = actions.find(id);
  if (it == actions.end()) return mole::fail(std::format("Unknown action '{}'", id));
  return std::cref(it->second);
}

bool ActionRegistry::is_action_enabled(std::string_view id, const ActionContext& context) const {
  // An unknown id is the documented normal "not enabled" path: call sites use the constants, user data is validated on load
  auto r_action = find(id);
  if (!r_action) return false;
  return r_action.value().get().enabled(context);
}

Result<void> ActionRegistry::queue_action(std::string_view id, const ActionContext& context) {
  MOLE_TRY_ASSIGN(const Action& action, find(id));
  // A disabled action is the documented no-op, like clicking a greyed-out item
  if (!action.enabled(context)) return mole::ok();

  queued_actions.push_back(QueuedAction{
    .asset_path = std::string(context.asset_path),
    .node = context.node,
    .asset = context.asset,
    .id = action.id,
    .editor_context = &context.editor_context,
    .project_assets = context.project_assets,
    .scene_context = context.scene_context,
    .command_timeline = context.command_timeline,
    .asset_history = context.asset_history,
    .workspace_modals = context.workspace_modals,
    .document_opener = context.document_opener
  });
  return mole::ok();
}

void ActionRegistry::run_queued_actions() {
  // Swap the queue out first, so actions queued by a running action wait for the next call
  std::vector<QueuedAction> queue = std::exchange(queued_actions, {});
  for (const QueuedAction& entry : queue) {
    ActionContext context{
      .editor_context = *entry.editor_context,
      .project_assets = entry.project_assets,
      .scene_context = entry.scene_context,
      .command_timeline = entry.command_timeline,
      .asset_history = entry.asset_history,
      .workspace_modals = entry.workspace_modals,
      .document_opener = entry.document_opener,
      .node = entry.node,
      .asset_path = entry.asset_path,
      .asset = entry.asset
    };
    // Queued actions are independent of each other, so every failure is logged
    auto r_run = run_action(entry.id, context);
    if (!r_run) {
      logger->error(r_run.failure(), "Action '{}' failed", entry.id);
    }
  }
}

Result<void> ActionRegistry::run_action(std::string_view id, const ActionContext& context) const {
  MOLE_TRY_ASSIGN(const Action& action, find(id));
  // The target may have gone stale since it was queued (e.g. a node deleted by an earlier entry): a no-op
  if (!action.enabled(context)) return mole::ok();

  MOLE_TRY(action.run(context), "action '{}'", id);
  return mole::ok();
}

} // mole
