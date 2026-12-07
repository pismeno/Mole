#include "osal/iwindow.hpp"

#include <memory>
#include <utility>

#include "osal/windowing/glfw_window.hpp"
#include "utils/result.hpp"

namespace mole {

Result<std::unique_ptr<IWindow>> IWindow::create(const WindowOptions& options) {
  auto window = std::unique_ptr<GlfwWindow>(new GlfwWindow(options));
  MOLE_TRY(window->init());
  return std::move(window);
}

} // mole
