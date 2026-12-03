#include <memory>
#include <utility>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glslang/Public/ShaderLang.h>

#include "editor/editor.hpp"
#include "osal/console_sink.hpp"
#include "osal/logger.hpp"
#include "utils/result.hpp"

int main() {
  using namespace mole;

  // Reports fatal errors from outside the Editor (which owns the logger its systems use).
  Logger logger;
  logger.add_sink(std::make_unique<ConsoleSink>(true));

  glslang::InitializeProcess();

  if (!glfwInit()) {
    logger.error("Failed to initialize GLFW");
    return 1;
  }

  auto r_create_editor = Editor::create();
  if (!r_create_editor) {
    logger.error(r_create_editor.failure(), "Failed to create editor");
    return 1;
  }
  std::unique_ptr<Editor> editor = std::move(r_create_editor).value();

  auto r_run = editor->run();
  if (!r_run) {
    logger.error(r_run.failure(), "Editor exited with an error");
    return 1;
  }

  glfwTerminate();
  glslang::FinalizeProcess();

  return 0;
}
