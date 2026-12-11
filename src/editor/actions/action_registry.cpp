#include "editor/actions/action_registry.hpp"

#include <format>
#include <functional>
#include <memory>
#include <span>
#include <string_view>

#include "editor/actions/action.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/actions/node_actions.hpp"
#include "editor/actions/scene_actions.hpp"
#include "utils/result.hpp"

namespace mole {

Result<std::unique_ptr<ActionRegistry>> ActionRegistry::create() {
  std::unique_ptr<ActionRegistry> registry(new ActionRegistry());
  MOLE_TRY(registry->init());
  return std::move(registry);
}

Result<void> ActionRegistry::init() {
  MOLE_TRY(register_actions(get_edit_actions()), "edit actions");
  MOLE_TRY(register_actions(get_node_actions()), "node actions");
  MOLE_TRY(register_actions(get_scene_actions()), "scene actions");
  return mole::ok();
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

Result<void> ActionRegistry::run_action(std::string_view id, const ActionContext& context) const {
  MOLE_TRY_ASSIGN(const Action& action, find(id));
  if (!action.enabled(context)) return mole::ok();

  MOLE_TRY(action.run(context), "action '{}'", id);
  return mole::ok();
}

} // mole
