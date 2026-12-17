#pragma once

namespace mole {

struct NodeSystemContext;
struct RenderingContext;
struct OSContext;
struct ResourcesContext;

class ActionRegistry;
class EditorLog;
class IDesktopShell;
class IFileDialogs;
class IImGuiBridge;
class ProcessOrchestrator;

/**
 * @brief Context for the editor Application layer.
 */
struct EditorContext {
  NodeSystemContext* node_system_context;
  RenderingContext* rendering_context;
  OSContext* os_context;
  ResourcesContext* resources_context;

  ProcessOrchestrator* process_orchestrator;
  IImGuiBridge* im_gui_bridge;
  EditorLog* editor_log;
  ActionRegistry* action_registry;
  IFileDialogs* file_dialogs;
  IDesktopShell* desktop_shell;
};

} // mole
