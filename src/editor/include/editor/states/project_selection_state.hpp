#pragma once

#include "editor/states/ieditor_state.hpp"

#include <memory>

#include "utils/result.hpp"

namespace mole {

struct EditorContext;
class IFileDialogs;
class IFileSystem;
class Logger;
class Project;

/** @brief First editor state: lets the user create a new project or load an existing one, then hands over to WorkspaceState. */
class ProjectSelectionState : public IEditorState {
public:
  explicit ProjectSelectionState(const EditorContext& context);
  ~ProjectSelectionState() override;

  void update() override;
  Result<void> render() override;
  void end_frame() override;

  [[nodiscard]] std::unique_ptr<IEditorState> take_next_state() override;
private:
  void create_project();
  void load_project();
  void open_workspace(std::unique_ptr<Project> project);

  bool create_requested = false;
  bool load_requested = false;
  std::unique_ptr<IEditorState> next_state;

  const EditorContext* context;
  IFileDialogs* file_dialogs;
  IFileSystem* file_system;
  Logger* logger;
};

} // mole
