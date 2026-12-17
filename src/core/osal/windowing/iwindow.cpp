#include "osal/iwindow.hpp"

#include <memory>
#include <utility>

#include "osal/windowing/glfw_window.hpp"
#include "utils/result.hpp"

namespace mole {

Result<std::unique_ptr<IWindow>> IWindow::create(const WindowOptions& options) {
  MOLE_TRY_ASSIGN(std::unique_ptr<IWindow> window, GlfwWindow::create(options));
  return window;

}

} // mole
