#pragma once

#include "editor/states/workspace/icommand.hpp"

#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "node_system/manager_reflector_binder.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

namespace mole {

class Scene;

/**
 * @brief Undoable edit of one manager's data on one node, stored as before/after JSON snapshots.
 */
class EditNodeManagerCommand : public ICommand {
public:
  using ReadBinder = ManagerReflectorBinder<JsonReadReflector>;

  explicit EditNodeManagerCommand(Scene* scene, ReadBinder* read_binder, UUID node_uuid, std::string type_id, nlohmann::json before, nlohmann::json after);

  Result<void> execute() override;
  Result<void> undo() override;

  /** @brief Applies manager JSON (in the JsonWriteReflector layout) to the node with the given UUID. */
  static Result<void> apply(Scene& scene, const ReadBinder& read_binder, UUID node_uuid, std::string_view type_id, const nlohmann::json& data);

private:
  UUID node_uuid;
  std::string type_id;
  nlohmann::json before;
  nlohmann::json after;

  Scene* scene;
  ReadBinder* read_binder;
};

} // mole
