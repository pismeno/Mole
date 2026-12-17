#if defined(MOLE_PLATFORM_WINDOWS)
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(MOLE_PLATFORM_APPLE)
#define GLFW_EXPOSE_NATIVE_COCOA
#endif

#include "osal/windowing/glfw_window.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <cstdint>
#include <string>

#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "osal/inputs/glfw_inputs.hpp"
#include "utils/result.hpp"

namespace mole {

GlfwWindow::GlfwWindow(const WindowOptions& options) :
  title(options.title),
  logical_width(options.logical_width),
  logical_height(options.logical_height),
  windowed_width(options.logical_width),
  windowed_height(options.logical_height),
  in_fullscreen(options.start_fullscreen) {}

GlfwWindow::~GlfwWindow() {
  glfwDestroyWindow(glfw_window);
}

Result<std::unique_ptr<GlfwWindow>> GlfwWindow::create(const WindowOptions& options) {
  std::unique_ptr<GlfwWindow> window(new GlfwWindow(options));

  glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

  window->glfw_window = glfwCreateWindow(window->logical_width, window->logical_height, window->title.c_str(), nullptr, nullptr);
  if (!window->glfw_window) {
    return mole::fail("failed to create GLFW window");
  }
  GLFWwindow* glfw_window = window->glfw_window;

  if (window->in_fullscreen) {
    window->set_fullscreen(true);
  }

  int framebuffer_w = 0;
  int framebuffer_h = 0;
  glfwGetFramebufferSize(glfw_window, &framebuffer_w, &framebuffer_h);
  window->framebuffer_width = static_cast<uint32_t>(framebuffer_w);
  window->framebuffer_height = static_cast<uint32_t>(framebuffer_h);

  glfwSetWindowUserPointer(glfw_window, window.get());

  glfwSwapInterval(1); // Enable vsync

  glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);

  glfwSetWindowSizeCallback(glfw_window, [](GLFWwindow* window, int width, int height) {
    auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));
    mole_window->window_resize_callback(mole_window->glfw_window, width, height);
  });

  glfwSetFramebufferSizeCallback(glfw_window, [](GLFWwindow* window, int width, int height) {
    auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));
    mole_window->frame_buffer_resize_callback(mole_window->glfw_window, width, height);
  });

  glfwSetKeyCallback(glfw_window, GlfwInputs::key_callback);
  glfwSetMouseButtonCallback(glfw_window, GlfwInputs::mouse_button_callback);
  glfwSetCursorPosCallback(glfw_window, GlfwInputs::cursor_pos_callback);
  glfwSetScrollCallback(glfw_window, GlfwInputs::scroll_callback);

  return std::move(window);
}

void GlfwWindow::update() {
  glfwMakeContextCurrent(glfw_window);

  glfwPollEvents();
  glfwSwapBuffers(glfw_window);
}

bool GlfwWindow::should_close() const noexcept {
  return glfwWindowShouldClose(glfw_window);
}

uint32_t GlfwWindow::get_logical_width() const {
  return logical_width;
}

uint32_t GlfwWindow::get_logical_height() const {
  return logical_height;
}

uint32_t GlfwWindow::get_framebuffer_width() const {
  return framebuffer_width;
}

uint32_t GlfwWindow::get_framebuffer_height() const {
  return framebuffer_height;
}

bool GlfwWindow::is_focused() const noexcept {
  return glfwGetWindowAttrib(glfw_window, GLFW_FOCUSED);
}

bool GlfwWindow::is_fullscreen() const noexcept {
  return in_fullscreen;
}

bool GlfwWindow::is_minimized() const noexcept {
  if (!glfw_window) return false;
  return glfwGetWindowAttrib(glfw_window, GLFW_ICONIFIED) != 0 || framebuffer_width == 0 || framebuffer_height == 0;
}

IInputs& GlfwWindow::get_inputs() {
  return inputs;
}

void GlfwWindow::set_fullscreen(bool fullscreen) {
  if (fullscreen) {
    glfwGetWindowPos(glfw_window, &windowed_x, &windowed_y);

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* vidmode = glfwGetVideoMode(monitor);

    in_fullscreen = true;
    glfwSetWindowMonitor(glfw_window, monitor, 0, 0, vidmode->width, vidmode->height, vidmode->refreshRate);
  } else {
    in_fullscreen = false;
    glfwSetWindowMonitor(glfw_window, nullptr, windowed_x, windowed_y, windowed_width, windowed_height, 0);
  }
}

void GlfwWindow::window_resize_callback(GLFWwindow *window, int width, int height) {
  if (width > 0 && height > 0) {
    logical_width = static_cast<uint32_t>(width);
    logical_height = static_cast<uint32_t>(height);

    if (!is_fullscreen()) {
      windowed_width = logical_width;
      windowed_height = logical_height;
    }
  } else {
    logical_width = 0;
    logical_height = 0;
  }
}

void GlfwWindow::frame_buffer_resize_callback(GLFWwindow *window, int width, int height) {
  framebuffer_width = width > 0 ? static_cast<uint32_t>(width) : 0;
  framebuffer_height = height > 0 ? static_cast<uint32_t>(height) : 0;
}

void* GlfwWindow::get_native_handle() const {
#if defined(MOLE_PLATFORM_WINDOWS)
  return (void*) glfwGetWin32Window(glfw_window);
#elif defined(MOLE_PLATFORM_APPLE)
  return (void*) glfwGetCocoaWindow(glfw_window);

#else
  return nullptr;
#endif
}

} // mole
