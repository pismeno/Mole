#pragma once

#include "osal/iinputs.hpp"

struct GLFWwindow;

namespace mole {

class GlfwWindow;

/**
 * @brief Class for handling GLFW inputs
 */
class GlfwInputs : public IInputs {
  friend class GlfwWindow;

public:
  explicit GlfwInputs() = default;

  // Keyboard
  bool is_key_pressed(EKeyCode key) noexcept override;  // True ONLY on the exact frame it was pressed
  bool is_key_held(EKeyCode key) noexcept override;     // True as long as the key is down
  bool is_key_released(EKeyCode key) noexcept override; // True ONLY on the exact frame it was let go

  // Mouse
  bool is_mouse_button_pressed(EMouseCode button) noexcept override;
  bool is_mouse_button_held(EMouseCode button) noexcept override;
  bool is_mouse_button_released(EMouseCode button) noexcept override;
  glm::vec2 get_mouse_position() noexcept override;
  float get_mouse_x() noexcept override;
  float get_mouse_y() noexcept override;
  glm::vec2 get_mouse_delta() noexcept override;
  float get_mouse_delta_x() noexcept override;
  float get_mouse_delta_y() noexcept override;
  float get_scroll_x() noexcept override;
  float get_scroll_y() noexcept override;
  float get_scroll_delta_x() noexcept override;
  float get_scroll_delta_y() noexcept override;

  void end_frame() noexcept override;

private:
  static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
  static void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
  static void cursor_pos_callback(GLFWwindow* window, double xpos, double ypos);
  static void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
  void handle_key(int key, int scancode, int action, int mods) noexcept;
  void handle_mouse_button(int button, int action, int mods) noexcept;
  void handle_cursor(double xpos, double ypos) noexcept;
  void handle_scroll(double xoffset, double yoffset) noexcept;

  // Mouse
  static const int MAX_MOUSE_BUTTONS = 16;
  bool current_mouse_state[MAX_MOUSE_BUTTONS]{};
  bool previous_mouse_state[MAX_MOUSE_BUTTONS]{};

  float mouse_x = 0.0f;
  float mouse_y = 0.0f;
  float previous_mouse_x = 0.0f;
  float previous_mouse_y = 0.0f;

  float scroll_x = 0.0f;
  float scroll_y = 0.0f;
  float previous_scroll_x = 0.0f;
  float previous_scroll_y = 0.0f;

  // Keyboard
  static const int MAX_KEYS = 512;
  bool current_key_state[MAX_KEYS]{};
  bool previous_key_state[MAX_KEYS]{};

  inline void end_frame_keys() noexcept;
  inline void end_frame_mouse() noexcept;
};

} // mole
