#include "editor/actions/scene_actions.hpp"

#include <array>
#include <span>

#include "editor/actions/action.hpp"
#include "editor/states/workspace/scene_context.hpp"
#include "editor/states/workspace/scene_document.hpp"
#include "utils/result.hpp"

namespace mole {

namespace {

// Every open scene has a document, so saving is possible whenever there is a scene
bool has_scene(const ActionContext& context) {
  return context.scene_context != nullptr;
}

Result<void> save_scene(const ActionContext& context) {
  MOLE_TRY(context.scene_context->scene_document->save());
  return mole::ok();
}

constexpr std::array SCENE_ACTIONS{
  Action{
    .id = SCENE_SAVE,
    .label = "Save",
    .enabled = &has_scene,
    .run = &save_scene
  }
};

} // anonymous

std::span<const Action> get_scene_actions() {
  return SCENE_ACTIONS;
}

} // mole
