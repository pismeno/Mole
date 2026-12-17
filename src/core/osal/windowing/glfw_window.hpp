#pragma once

#include "osal/iwindow.hpp"

#include <cstdint>
#include <memory>
#include <string>

#include "osal/inputs/glfw_inputs.hpp"
#include "utils/result.hpp"

struct GLFWwindow;

namespace mole {

class GlfwWindow : public IWindow {
  friend class GlfwInputs;

public:
  ~GlfwWindow() override;

  void update() override;
  bool should_close() const noexcept override;
  uint32_t get_logical_width() const override;
  uint32_t get_logical_height() const override;
  uint32_t get_framebuffer_width() const override;
  uint32_t get_framebuffer_height() const override;
  bool is_focused() const noexcept override;
  bool is_fullscreen() const noexcept override;
  bool is_minimized() const noexcept override;
  void set_fullscreen(bool fullscreen) override;
  IInputs& get_inputs() override;
  void* get_native_handle() const override;

  static Result<std::unique_ptr<GlfwWindow>> create(const WindowOptions& options);

private:
  explicit GlfwWindow(const WindowOptions& options);

  void window_resize_callback(GLFWwindow* window, int width, int height);
  void frame_buffer_resize_callback(GLFWwindow* window, int width, int height);

  GLFWwindow* glfw_window = nullptr;

  std::string title;

  uint32_t logical_width;
  uint32_t logical_height;
  uint32_t framebuffer_width = 0;
  uint32_t framebuffer_height = 0;

  uint32_t windowed_width;
  uint32_t windowed_height;
  int windowed_x = 0;
  int windowed_y = 0;
  bool in_fullscreen;

  GlfwInputs inputs;
};

} // mole
