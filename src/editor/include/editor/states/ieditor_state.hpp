#pragma once

#include <memory>

#include "utils/result.hpp"

namespace mole {

class IEditorState {
public:
  virtual ~IEditorState() = default;

  virtual void update() = 0;
  /** @brief Renders the state (its own render targets + ImGui windows). Forwards fatal renderer errors; a skipped pass is ok. */
  virtual Result<void> render() = 0;
  virtual void end_frame() = 0;

  /**
   * @brief Hands over the state that should replace this one, or nullptr to stay. Polled by the Editor after
   * end_frame(), so the swap always happens between frames.
   */
  [[nodiscard]] virtual std::unique_ptr<IEditorState> take_next_state() = 0;
};

} // mole
