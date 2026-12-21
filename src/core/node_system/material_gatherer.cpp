#include "node_system/material_gatherer.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "node_system/managers/drawable_manager.hpp"
#include "node_system/scene.hpp"
#include "resources/material_types.hpp"
#include "utils/result.hpp"

namespace mole {

Result<std::vector<MaterialID>> MaterialGatherer::gather_material_ids(const Scene& scene) {
  MOLE_TRY_ASSIGN(const DrawableManager& drawable_manager, scene.get_manager<DrawableManager>());
  const auto& drawables = drawable_manager.get_all_drawables();

  std::vector<MaterialID> material_ids;

  for (const auto& drawable : drawables) {
    if (std::find(material_ids.begin(), material_ids.end(), drawable.material_id) == material_ids.end()) {
      material_ids.push_back(drawable.material_id);
    }
  }

  return std::move(material_ids);
}

} // mole
