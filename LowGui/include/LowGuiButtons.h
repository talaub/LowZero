#pragma once

#include "LowGuiApi.h"

#include "LowMath.h"
#include "LowUtilContainers.h"

namespace Low {
  namespace Gui {
    bool LOW_GUI_API Button(
        const char *p_Label, bool p_Disabled = false,
        const char *p_Icon = nullptr,
        Low::Math::Color p_IconColor = Low::Math::Color(1.0f, 1.0f,
                                                        1.0f, 1.0f));

    bool LOW_GUI_API DetailButton(
        const Util::String &p_Text,
        Util::Function<void()> p_Subline = nullptr,
        const char *p_Icon = nullptr,
        Low::Math::Color p_IconColor = Low::Math::Color(1.0f, 1.0f,
                                                        1.0f, 1.0f),
        const bool p_Selected = false);
    bool LOW_GUI_API AddButton(bool p_Disabled = false);
    bool LOW_GUI_API AddButton(const char *p_Label,
                               bool p_Disabled = false);
    bool LOW_GUI_API SaveButton(bool p_Disabled = false);
    bool LOW_GUI_API ClearButton(bool p_Disabled = false);
    bool LOW_GUI_API DeleteButton(bool p_Disabled = false);
    bool LOW_GUI_API EditButton(bool p_Disabled = false);
    bool LOW_GUI_API EditButton(const char *p_Label,
                                bool p_Disabled = false);

    bool LOW_GUI_API ToggleButtonSimple(const char *p_Label,
                                        bool *p_Value);
  } // namespace Gui
} // namespace Low
