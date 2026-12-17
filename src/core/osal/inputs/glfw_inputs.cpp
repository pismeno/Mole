#include "osal/inputs/glfw_inputs.hpp"

#include <cstdint>

#include <GLFW/glfw3.h>

#include "osal/windowing/glfw_window.hpp"

namespace mole {

bool GlfwInputs::is_key_held(EKeyCode key) noexcept { return current_key_state[(uint16_t)key]; }

bool GlfwInputs::is_key_pressed(EKeyCode key) noexcept {
  return current_key_state[(uint16_t)key] && !previous_key_state[(uint16_t)key];
}

bool GlfwInputs::is_key_released(EKeyCode key) noexcept {
  return !current_key_state[(uint16_t)key] && previous_key_state[(uint16_t)key];
}

bool GlfwInputs::is_mouse_button_held(EMouseCode button) noexcept { return current_mouse_state[(uint16_t)button]; }

bool GlfwInputs::is_mouse_button_pressed(EMouseCode button) noexcept {
  return current_mouse_state[(uint16_t)button] && !previous_mouse_state[(uint16_t)button];
}

bool GlfwInputs::is_mouse_button_released(EMouseCode button) noexcept {
  return !current_mouse_state[(uint16_t)button] && previous_mouse_state[(uint16_t)button];
}

glm::vec2 GlfwInputs::get_mouse_position() noexcept { return glm::vec2(mouse_x, mouse_y); }

float GlfwInputs::get_mouse_x() noexcept { return mouse_x; }

float GlfwInputs::get_mouse_y() noexcept { return mouse_y; }

glm::vec2 GlfwInputs::get_mouse_delta() noexcept { return glm::vec2(get_mouse_delta_x(), get_mouse_delta_y()); }

float GlfwInputs::get_mouse_delta_y() noexcept { return mouse_y - previous_mouse_y; }

float GlfwInputs::get_mouse_delta_x() noexcept { return mouse_x - previous_mouse_x; }

float GlfwInputs::get_scroll_x() noexcept { return scroll_x; }

float GlfwInputs::get_scroll_y() noexcept { return scroll_y; }

float GlfwInputs::get_scroll_delta_x() noexcept { return scroll_x - previous_scroll_x; }

float GlfwInputs::get_scroll_delta_y() noexcept { return scroll_y - previous_scroll_y; }

void GlfwInputs::end_frame() noexcept {
  end_frame_keys();
  end_frame_mouse();
}

inline void GlfwInputs::end_frame_keys() noexcept {
  for (int i = 0; i < MAX_KEYS; i++) {
    previous_key_state[i] = current_key_state[i];
  }
}

inline void GlfwInputs::end_frame_mouse() noexcept {
  for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) {
    previous_mouse_state[i] = current_mouse_state[i];
  }
}

void GlfwInputs::key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));

  if (mole_window) {
    mole_window->inputs.handle_key(key, scancode, action, mods);
  }
}

void GlfwInputs::mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
  auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));

  if (mole_window) {
    mole_window->inputs.handle_mouse_button(button, action, mods);
  }
}

void GlfwInputs::cursor_pos_callback(GLFWwindow* window, double xpos, double ypos) {
  auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));

  if (mole_window) {
    mole_window->inputs.handle_cursor(xpos, ypos);
  }
}

void GlfwInputs::scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
  auto* mole_window = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));

  if (mole_window) {
    mole_window->inputs.handle_scroll(xoffset, yoffset);
  }
}

void GlfwInputs::handle_key(int key, int scancode, int action, int mods) noexcept {
  if (key < 0 || key >= MAX_KEYS) {
    return; // Ignore out-of-bounds keys
  }

  // Converting to local key codes is not needed, since GLFW codes are matching with ours
  if (action == GLFW_PRESS) {
    current_key_state[key] = true;
  } else if (action == GLFW_RELEASE) {
    current_key_state[key] = false;
  }
}

void GlfwInputs::handle_mouse_button(int button, int action, int mods) noexcept {
  if (button < 0 || action >= MAX_MOUSE_BUTTONS) {
    return; // Ignore out-of-bounds keys
  }

  // Converting to local key codes is not needed, since GLFW codes are matching with ours
  if (action == GLFW_PRESS) {
    current_mouse_state[button] = true;
  } else if (action == GLFW_RELEASE) {
    current_mouse_state[button] = false;
  }
}

void GlfwInputs::handle_cursor(double xpos, double ypos) noexcept {
  auto x = (float)xpos;
  auto y = (float)ypos;

  mouse_x = x;
  mouse_y = y;
}

void GlfwInputs::handle_scroll(double xoffset, double yoffset) noexcept {
  auto x = (float)xoffset;
  auto y = (float)yoffset;

  scroll_x = x;
  scroll_y = y;
}

} // mole
