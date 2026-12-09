#include "editor/context_menus.hpp"

#include <string>
#include <string_view>

#include <imgui.h>

#include "editor/im_gui_scopes.hpp"
#include "editor/node_operations.hpp"
#include "node_system/node_types.hpp"
#include "node_system/scene.hpp"
#include "utils/result.hpp"

namespace mole {

Result<void> render_node_menu(NodeOperations& node_operations, const Scene& scene, NodeID target) {
  if (ImGuiMenuScope menu{target.is_valid() ? "Add Child" : "Add Node"}) {
    for (std::string_view type : scene.get_node_types()) {
      if (ImGui::MenuItem(std::string(type).c_str())) {
        MOLE_TRY(node_operations.create_child(target, type));
      }
    }
  }

  if (target.is_valid()) {
    ImGui::Separator();
    if (ImGui::MenuItem("Delete")) {
      MOLE_TRY(node_operations.destroy(target));
    }
  }

  return mole::ok();
}

} // mole
