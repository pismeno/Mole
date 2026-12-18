#include "editor/states/workspace/material_session.hpp"

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "editor/actions/action.hpp"
#include "editor/actions/action_registry.hpp"
#include "editor/actions/edit_actions.hpp"
#include "editor/editor_context.hpp"
#include "editor/im_gui_scopes.hpp"
#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/ieditor_panel.hpp"
#include "editor/states/workspace/material_document.hpp"
#include "editor/states/workspace/panels/material_preview_panel.hpp"
#include "editor/states/workspace/panels/material_properties_panel.hpp"
#include "editor/states/workspace/panels/material_shaders_panel.hpp"
#include "osal/logger.hpp"
#include "osal/os_context.hpp"
#include "resources/material_pool.hpp"
#include "resources/resources_context.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

namespace mole {

MaterialSession::MaterialSession(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline) :
  project_assets(project_assets),
  command_timeline(command_timeline),
  editor_context(&context),
  action_registry(context.action_registry),
  material_pool(context.resources_context->material_pool),
  logger(context.os_context->logger) {}

MaterialSession::~MaterialSession() = default;

Result<std::unique_ptr<MaterialSession>> MaterialSession::create(const EditorContext& context, ProjectAssets* project_assets, CommandTimeline* command_timeline, std::string material_asset_path) {
  std::unique_ptr<MaterialSession> session(new MaterialSession(context, project_assets, command_timeline));

  MOLE_TRY_ASSIGN(session->material_document, MaterialDocument::create(context, std::move(material_asset_path), project_assets));
  // Opening isn't an edit: only changes after this point are auto-saved
  MOLE_TRY_ASSIGN(session->saved_version, session->material_pool->get_version(session->material_document->get_material_id()), "material {}", session->material_document->get_relative_asset_path());
  session->command_history = std::make_unique<CommandHistory>(command_timeline);

  session->material_context = MaterialContext{
    .material_document = session->material_document.get(),
    .command_history = session->command_history.get()
  };

  const MaterialContext& material_context = session->material_context;
  MOLE_TRY_ASSIGN(std::unique_ptr<MaterialPreviewPanel> preview_panel, MaterialPreviewPanel::create(context, material_context));
  session->panels.push_back(std::move(preview_panel));
  session->panels.push_back(std::make_unique<MaterialShadersPanel>(context, material_context));
  session->panels.push_back(std::make_unique<MaterialPropertiesPanel>(context, material_context, project_assets));

  return std::move(session);
}

void MaterialSession::update() {
  // Mid-drag the pool changes every frame; saving (and recooking) waits until the widget is released
  if (edit_in_progress) return;

  auto r_version = material_pool->get_version(material_document->get_material_id());
  if (!r_version) {
    logger->error(r_version.failure(), "Material {} is no longer in the material pool", material_document->get_relative_asset_path());
    return;
  }
  if (r_version.value() == saved_version) return;

  save();
}

void MaterialSession::end_frame() {}

void MaterialSession::save_now() {
  save();
}

void MaterialSession::save() {
  auto r_save = material_document->save();
  if (!r_save) {
    logger->error(r_save.failure(), "Auto-save of material {} failed", material_document->get_relative_asset_path());
  }

  // Set even on failure: a failed save is retried on the next edit, not every frame
  auto r_version = material_pool->get_version(material_document->get_material_id());
  if (!r_version) {
    logger->error(r_version.failure(), "Material {} is no longer in the material pool", material_document->get_relative_asset_path());
    return;
  }
  saved_version = r_version.value();
}

Result<void> MaterialSession::handle_shortcuts() {
  // Undoing mid-drag would fight the widget's live preview and its pending undo snapshot
  if (ImGui::IsAnyItemActive()) return mole::ok();

  ActionContext action_context{
    .editor_context = *editor_context,
    .project_assets = project_assets,
    .command_timeline = command_timeline
  };

  // A disabled action (nothing to undo) is a no-op in queue_action
  const ImGuiInputFlags flags = ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_Repeat;
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, flags)) {
    MOLE_TRY(action_registry->queue_action(EDIT_UNDO, action_context), "Ctrl+Z shortcut");
  }
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, flags)) {
    MOLE_TRY(action_registry->queue_action(EDIT_REDO, action_context), "Ctrl+Y shortcut");
  }

  return mole::ok();
}

Result<void> MaterialSession::render(uint32_t /*dockspace_id*/) {
  // Independent of the ID stack: BeginTabBar pushes its ID, and the keep-alive path may run without the tab bar
  const ImGuiID tab_dockspace_id = ImHashStr("MaterialTabDockspace");
  const std::string label = std::format("{}###MaterialTab", material_document->get_relative_asset_path());

  // Same as the scene tab: material panels dock only inside this tab (or float), and other windows can't dock into it
  ImGuiWindowClass panel_class;
  panel_class.ClassId = tab_dockspace_id;
  panel_class.DockingAllowUnclassed = false;

  bool open = true;
  const ImGuiTabItemFlags tab_flags = select_requested ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
  ImGuiTabItemScope tab{label.c_str(), &open, tab_flags};
  selected = static_cast<bool>(tab);
  // Kept while the host window is hidden, so the tab still comes to the front once the host shows
  if (selected) select_requested = false;
  close_requested = !open;
  if (!tab) {
    // Hidden tab or hidden host window: windows docked into an unsubmitted dockspace would undock. The class is passed
    // here too because DockSpace overwrites the node's class on every call
    ImGui::DockSpace(tab_dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_KeepAliveOnly, &panel_class);
    edit_in_progress = false;
    return mole::ok();
  }

  // Checked once, on the tab's first visible frame. The node usually exists by then: a newly opened tab is selected one
  // frame late, and the keep-alive DockSpace above already created it on the hidden frame. An unsplit node means the
  // default layout was never built (the panels would end up tabbed together), and the ini keeps that across runs
  if (!layout_checked) {
    layout_checked = true;
    ImGuiDockNode* node = ImGui::DockBuilderGetNode(tab_dockspace_id);
    if (!node || node->IsLeafNode()) {
      build_default_layout(tab_dockspace_id);
    }
  }
  ImGui::DockSpace(tab_dockspace_id, ImVec2(0.0f, 0.0f), 0, &panel_class);

  // Panel failures are rare and user-triggered: keep the first, WorkspaceState logs it
  FirstFailure failures;
  for (const auto& panel : panels) {
    // Applies to the panel's own window: every material panel begins its window before any other window
    ImGui::SetNextWindowClass(&panel_class);
    failures.keep(panel->render(tab_dockspace_id));
  }
  edit_in_progress = ImGui::IsAnyItemActive();
  MOLE_TRY(std::move(failures).take());
  return mole::ok();
}

void MaterialSession::build_default_layout(uint32_t dockspace_id) {
  ImGui::DockBuilderRemoveNode(dockspace_id); // no-op when it doesn't exist yet
  ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
  ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetContentRegionAvail());

  ImGuiID center_id = dockspace_id;
  ImGuiID shaders_id = ImGui::DockBuilderSplitNode(center_id, ImGuiDir_Right, 0.3f, nullptr, &center_id);
  const ImGuiID properties_id = ImGui::DockBuilderSplitNode(shaders_id, ImGuiDir_Down, 0.8f, nullptr, &shaders_id);

  ImGui::DockBuilderDockWindow(MaterialPreviewPanel::WINDOW_NAME, center_id);
  ImGui::DockBuilderDockWindow(MaterialShadersPanel::WINDOW_NAME, shaders_id);
  ImGui::DockBuilderDockWindow(MaterialPropertiesPanel::WINDOW_NAME, properties_id);
  ImGui::DockBuilderFinish(dockspace_id);
}

Result<void> MaterialSession::render_modals() {
  return mole::ok();
}

bool MaterialSession::is_selected() const {
  return selected;
}

bool MaterialSession::is_close_requested() const {
  return close_requested;
}

const MaterialDocument& MaterialSession::get_document() const {
  return *material_document;
}

} // mole
