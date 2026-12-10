#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>

#include "editor/actions/action.hpp"
#include "utils/result.hpp"
#include "utils/string_hash.hpp"

namespace mole {

/**
 * @brief Editor-wide table of named actions. Menus and shortcuts trigger them by id (the *_actions.hpp constants)
 * instead of calling the underlying systems directly. Holds no session state: every call gets its ActionContext.
 */
class ActionRegistry {
public:
  /** @brief Creates the registry with every built-in action table; fails on a duplicate id. */
  static Result<std::unique_ptr<ActionRegistry>> create();

  /** @brief Looks up an action by id; an unknown id is a failure. */
  [[nodiscard]] Result<std::reference_wrapper<const Action>> find(std::string_view id) const;

  /** @brief Whether the action may run in this context. An unknown id is simply false. */
  [[nodiscard]] bool is_action_enabled(std::string_view id, const ActionContext& context) const;

  /**
   * @brief Runs the action if it is enabled in this context; a disabled action is a no-op (like a greyed-out item).
   * An unknown id is a failure.
   */
  Result<void> run_action(std::string_view id, const ActionContext& context) const;

private:
  ActionRegistry() = default;

  Result<void> init();
  Result<void> register_actions(std::span<const Action> table);

  // Keys view the ids of the static action tables, so they never dangle
  std::unordered_map<std::string_view, Action, StringHash, std::equal_to<>> actions;
};

} // mole
