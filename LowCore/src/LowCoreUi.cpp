#include "LowCoreUi.h"
#include "LowRenderer.h"
#include "LowRendererRenderView.h"
#include "LowUtilLogger.h"

#include "LowCoreUiWidgetInstance.h"
#include "LowCoreUiControllerInstance.h"

namespace Low {
  namespace Core {
    namespace UI {
      Element g_HoveredElement;

      void set_hovered_element(Element p_Element)
      {
        if (p_Element == g_HoveredElement) {
          return;
        }
        if (g_HoveredElement.is_alive() &&
            g_HoveredElement != p_Element) {
          WidgetInstance l_WidgetInstance =
              g_HoveredElement.get_widget_instance();
          if (l_WidgetInstance.is_alive()) {
            ControllerInstance l_ControllerInstance =
                l_WidgetInstance.get_controller_instance();
            if (l_ControllerInstance.is_alive()) {
              l_ControllerInstance.handle_mouse_exit(
                  g_HoveredElement);
            }
          }
        }
        g_HoveredElement = p_Element;

        if (g_HoveredElement.is_alive()) {
          WidgetInstance l_WidgetInstance =
              g_HoveredElement.get_widget_instance();
          if (l_WidgetInstance.is_alive()) {
            ControllerInstance l_ControllerInstance =
                l_WidgetInstance.get_controller_instance();
            if (l_ControllerInstance.is_alive()) {
              l_ControllerInstance.handle_mouse_enter(
                  g_HoveredElement);
            }
          }
        }
      }

      Element get_hovered_element()
      {
        return g_HoveredElement;
      }

      Math::Vector2
      project_world_position(const Math::Vector3 &p_Position)
      {
        Renderer::RenderView l_RenderView =
            Renderer::get_game_renderview();
        const Math::Vector2 l_InvalidPosition(-1000000.0f);
        if (!l_RenderView.is_alive()) {
          return l_InvalidPosition;
        }

        const Math::UVector2 l_Dimensions =
            l_RenderView.get_dimensions();
        if (l_Dimensions.x == 0u || l_Dimensions.y == 0u) {
          return l_InvalidPosition;
        }

        Math::Vector3 l_Forward = l_RenderView.get_camera_direction();
        if (glm::dot(l_Forward, l_Forward) <= LOW_MATH_EPSILON) {
          return l_InvalidPosition;
        }
        l_Forward = glm::normalize(l_Forward);

        Math::Vector3 l_Right = glm::cross(l_Forward, LOW_VECTOR3_UP);
        if (glm::dot(l_Right, l_Right) <= LOW_MATH_EPSILON) {
          l_Right = LOW_VECTOR3_RIGHT;
        } else {
          l_Right = glm::normalize(l_Right);
        }
        const Math::Vector3 l_Up =
            glm::normalize(glm::cross(l_Right, l_Forward));

        const Math::Vector3 l_ToPosition =
            p_Position - l_RenderView.get_camera_position();
        const float l_Depth = glm::dot(l_ToPosition, l_Forward);
        if (l_Depth <= 0.1f) {
          return l_InvalidPosition;
        }

        const float l_Aspect =
            (float)l_Dimensions.x / (float)l_Dimensions.y;
        const float l_HalfFovTan = glm::tan(
            glm::radians(l_RenderView.get_camera_fov()) * 0.5f);
        if (l_HalfFovTan <= LOW_MATH_EPSILON) {
          return l_InvalidPosition;
        }

        const float l_NdcX = glm::dot(l_ToPosition, l_Right) /
                             (l_Depth * l_HalfFovTan * l_Aspect);
        const float l_NdcY =
            -glm::dot(l_ToPosition, l_Up) / (l_Depth * l_HalfFovTan);
        const Math::Vector2 l_ScreenPosition(
            (l_NdcX + 1.0f) * 0.5f * (float)l_Dimensions.x,
            (l_NdcY + 1.0f) * 0.5f * (float)l_Dimensions.y);

        const float l_UiZoom = l_RenderView.get_ui_camera_zoom();
        if (glm::abs(l_UiZoom) <= LOW_MATH_EPSILON) {
          return l_InvalidPosition;
        }
        const Math::Vector2 l_UiPanning =
            l_RenderView.get_ui_camera_position();
        return Math::Vector2(
            l_ScreenPosition.x / l_UiZoom + l_UiPanning.x,
            (float)l_Dimensions.y -
                (((float)l_Dimensions.y - l_ScreenPosition.y) /
                     l_UiZoom +
                 l_UiPanning.y));
      }
    } // namespace UI
  }   // namespace Core
} // namespace Low
