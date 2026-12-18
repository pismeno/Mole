#include "editor/states/project_selection_state.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

#include <imgui.h>

#include "editor/editor_context.hpp"
#include "editor/ifile_dialogs.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/project.hpp"
#include "editor/states/workspace/workspace_state.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "utils/result.hpp"

namespace mole {

ProjectSelectionState::ProjectSelectionState(const EditorContext& context) :
  context(&context),
  file_dialogs(context.file_dialogs),
  file_system(context.os_context->file_system),
  logger(context.os_context->logger) {}

ProjectSelectionState::~ProjectSelectionState() = default;

void ProjectSelectionState::update() {
  // Dialogs block and run their own message loop, so they're opened here instead of inside the ImGui frame
  if (create_requested) {
    create_requested = false;
    create_project();
  }
  if (load_requested) {
    load_requested = false;
    load_project();
  }
}

void ProjectSelectionState::create_project() {
  // TODO replace with a name/location popup; for now the project is named after the folder picked here
  auto r_location = file_dialogs->pick_folder({
    .title = "Create Project (choose or create an empty folder)"
  });
  if (!r_location) {
    logger->error(r_location.failure(), "Failed to open the project folder dialog");
    return;
  }
  std::optional<std::filesystem::path> location = std::move(r_location).value();
  if (!location) return; // cancelled, documented normal path

  ProjectOptions options{
    .name = location->filename().string(),
    .location = std::move(*location)
  };
  auto r_project = Project::create(options, file_system);
  if (!r_project) {
    logger->error(r_project.failure(), "Failed to create project in {}", options.location.string());
    return;
  }

  open_workspace(std::move(r_project).value());
}

void ProjectSelectionState::load_project() {
  auto r_location = file_dialogs->pick_folder({
    .title = "Open Project"
  });
  if (!r_location) {
    logger->error(r_location.failure(), "Failed to open the project folder dialog");
    return;
  }
  std::optional<std::filesystem::path> location = std::move(r_location).value();
  if (!location) return; // cancelled, documented normal path

  auto r_project = Project::load(*location);
  if (!r_project) {
    logger->error(r_project.failure(), "Failed to load project from {}", location->string());
    return;
  }

  open_workspace(std::move(r_project).value());
}

void ProjectSelectionState::open_workspace(std::unique_ptr<Project> project) {
  auto r_workspace = WorkspaceState::create(std::move(project), *context);
  if (!r_workspace) {
    logger->error(r_workspace.failure(), "Failed to open workspace");
    return;
  }
  next_state = std::move(r_workspace).value();
}

Result<void> ProjectSelectionState::render() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

  const int window_flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_AlwaysAutoResize;
  if (ImGuiPanelScope panel{"Mole Editor", nullptr, window_flags}) {
    const ImVec2 button_size(200.0f, 0.0f);

    if (ImGui::Button("Create Project", button_size)) {
      create_requested = true;
    }
    if (ImGui::Button("Load Project", button_size)) {
      load_requested = true;
    }
  }

  return mole::ok();
}

void ProjectSelectionState::end_frame() {}

std::unique_ptr<IEditorState> ProjectSelectionState::take_next_state() { return std::move(next_state); }

} // mole
