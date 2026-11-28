#pragma once 

#include <cstdint>

#include "utils/result.hpp"

namespace mole {

class IEditorPanel {
public:
  virtual ~IEditorPanel() = default;

  virtual Result<void> render(uint32_t dockspace_id) = 0;
};
  
} // mole