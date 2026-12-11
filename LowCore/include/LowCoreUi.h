#pragma once

#include "LowCoreApi.h"
#include "LowCoreUiElement.h"

namespace Low {
  namespace Core {
    namespace UI {
      Element LOW_CORE_API get_hovered_element();
      void set_hovered_element(Element p_Element);

      LOW_FUNCTION(scripting, bind_namespace = "UI")
      Math::Vector2
      project_world_position(LOW_PARAM(in)
                                 const Math::Vector3 &p_Position);
    } // namespace UI
  }   // namespace Core
} // namespace Low
