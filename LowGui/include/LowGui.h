#pragma once

#include "LowGuiApi.h"

#include "LowMath.h"

#include "LowUtilContainers.h"
#include "LowUtilName.h"

#include "imgui.h"

namespace Low {
  namespace Gui {
    LOW_GUI_API bool Vector2Edit(Math::Vector2 &p_Vector,
                                 float p_MaxWidth = -1.0f);
    LOW_GUI_API bool Vector3Edit(Math::Vector3 &p_Vector,
                                 float p_MaxWidth = -1.0f);
    LOW_GUI_API bool Vector4Edit(Math::Vector4 &p_Vector,
                                 float p_MaxWidth = -1.0f);
    LOW_GUI_API bool EulerEdit(Math::Quaternion &p_Quaternion,
                               float p_MaxWidth = -1.0f);

    bool LOW_GUI_API spinner(const char *label, float radius,
                             int thickness, Math::Color p_Color);

    void LOW_GUI_API Heading2(const char *p_Text);

    void LOW_GUI_API SectionHeader(const char *p_Icon,
                                   const char *p_Title);

    bool LOW_GUI_API SearchField(Util::String p_Label,
                                 char *p_SearchString, int p_Length,
                                 ImVec2 p_IconOffset = ImVec2(0.0f,
                                                              0.0f),
                                 float p_Width = 0.0f);

    bool LOW_GUI_API Checkbox(const char *label, bool *v,
                              float p_Scale = 1.0f);

    bool LOW_GUI_API DragFloatWithButtons(
        const char *label, float *value, float speed = 1.0f,
        float min = 0.0f, float max = 0.0f,
        const char *format = "%.3f", float p_Scale = 1.0f);

    bool LOW_GUI_API ColorRGBInput(const char *label,
                                   Math::ColorRGB *value,
                                   float p_Scale = 1.0f);
    bool LOW_GUI_API ColorRGBAInput(const char *label,
                                    Math::Color *value,
                                    float p_Scale = 1.0f);

    void LOW_GUI_API VerticalSeparator(float p_Padding = 8.0f);

    bool LOW_GUI_API DragIntWithButtons(const char *label, int *value,
                                        int speed = 1,
                                        int min = -50000,
                                        int max = 50000,
                                        const char *format = "%d",
                                        float p_Scale = 1.0f);

    bool LOW_GUI_API ButtonRounding(const char *p_Text, u32 p_Flags,
                                    float p_ButtonWidth = 0.0f);
    bool LOW_GUI_API ButtonNoRounding(const char *p_Text,
                                      float p_ButtonWidth = 0.0f);

    bool LOW_GUI_API CollapsingHeaderButton(const char *label,
                                            u32 p_Flags,
                                            const char *button_label);

    bool LOW_GUI_API CollapsingHeader(const char *label,
                                      ImGuiTreeNodeFlags flags = 0);
    bool LOW_GUI_API CollapsibleHeader(
        const char *p_Label, const char *p_Icon = nullptr,
        Math::Color p_AccentColor = Math::Color(1.0f, 1.0f, 1.0f,
                                                1.0f),
        bool p_DefaultOpen = true);
    bool LOW_GUI_API CollapsibleHeader(const char *p_Label,
                                       const char *p_Icon,
                                       Math::Color p_AccentColor,
                                       const char *p_ActionIcon,
                                       bool *p_ActionClicked,
                                       bool p_DefaultOpen = true);

    bool LOW_GUI_API InputText(Util::String p_Label, char *p_Text,
                               int p_Length,
                               ImGuiInputTextFlags p_Flags = 0,
                               float p_Scale = 1.0f,
                               ImGuiInputTextCallback p_Callback = nullptr,
                               void *p_UserData = nullptr);
    bool LOW_GUI_API InputText(Util::String p_Label,
                               Util::String &p_Text,
                               int p_Length = 256,
                               ImGuiInputTextFlags p_Flags = 0,
                               float p_Scale = 1.0f);
    bool LOW_GUI_API NameInput(Util::String p_Label,
                               Util::Name &p_Name, int p_Length = 256,
                               ImGuiInputTextFlags p_Flags = 0,
                               float p_Scale = 1.0f);
  } // namespace Gui
} // namespace Low
