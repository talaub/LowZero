#include "LowGuiButtons.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "LowGuiFonts.h"
#include "IconsFontAwesome5.h"
#include "IconsLucide.h"
#include "LowGuiThemes.h"
#include "LowGuiIcons.h"

namespace Low {
  namespace Gui {

    bool Button(const char *p_Label, bool p_Disabled,
                const char *p_Icon, Low::Math::Color p_IconColor)
    {
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems)
        return false;

      ImGuiContext &g = *ImGui::GetCurrentContext();
      ImGuiStyle &style = g.Style;

      ImVec2 l_LabelSize = ImGui::CalcTextSize(p_Label);
      ImVec2 l_IconSize{15.0f, 15.0f};
      const float l_TextIconSpacing = 7.0f;
      const ImVec2 l_Spacing{10.0f, 5.0f};
      const float l_ContentHeight =
          LOW_MATH_MAX(l_IconSize.y, l_LabelSize.y);

      ImVec2 l_Size =
          ImVec2(l_IconSize.x + l_LabelSize.x + l_TextIconSpacing +
                     (l_Spacing.x * 2.0f),
                 l_ContentHeight + (l_Spacing.y * 2.0f));
      if (p_Icon == nullptr) {
        l_Size = ImVec2(l_LabelSize.x + (l_Spacing.x * 2.0f),
                        l_ContentHeight + (l_Spacing.y * 2.0f));
      }

      ImVec2 l_Position = ImGui::GetCursorScreenPos();
      ImRect bb(l_Position, ImVec2(l_Position.x + l_Size.x,
                                   l_Position.y + l_Size.y));
      ImGui::ItemSize(bb);
      ImGuiID id = window->GetID(p_Label);
      if (!ImGui::ItemAdd(bb, id))
        return false;

      bool hovered = ImGui::IsItemHovered();
      bool held = ImGui::IsItemActive();
      ImU32 border_col =
          color_to_imcolor(theme_get_current().buttonBorder);
      ImU32 bg_col =
          held ? color_to_imcolor(theme_get_current().buttonActive)
          : hovered
              ? color_to_imcolor(theme_get_current().buttonHover)
              : color_to_imcolor(theme_get_current().button);

      float rounding = 3.0f;

      // Draw background and border
      window->DrawList->AddRectFilled(bb.Min, bb.Max, bg_col,
                                      rounding);
      window->DrawList->AddRect(bb.Min, bb.Max, border_col, rounding,
                                0, 1.0f);

      if (p_Icon != nullptr) {
        const ImVec2 l_IconPosition{l_Position.x + l_Spacing.x,
                                    l_Position.y + l_Spacing.y};
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            color_to_imvec4(Math::Color(p_IconColor.r, p_IconColor.g,
                                        p_IconColor.b, 1.0f)));
        ImGui::RenderText(l_IconPosition, p_Icon);
        ImGui::PopStyleColor();
      }

      // Draw label text
      ImVec2 l_TextPos{l_Position.x + l_Spacing.x + l_IconSize.x +
                           l_TextIconSpacing,
                       l_Position.y + l_Spacing.y};

      if (p_Icon == nullptr) {
        l_TextPos.x = l_Position.x + l_Spacing.x;
      }

      ImGui::PushClipRect(bb.Min, bb.Max, true);
      ImGui::RenderText(l_TextPos, p_Label);
      ImGui::PopClipRect();

      ImGui::SetCursorScreenPos(l_Position);
      return ImGui::InvisibleButton(p_Label, l_Size) && !p_Disabled;
    }

    bool DetailButton(const Util::String &p_Text,
                      Util::Function<void()> p_Subline,
                      const char *p_Icon,
                      Low::Math::Color p_IconColor,
                      const bool p_Selected)
    {
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems) {
        return false;
      }

      const ImGuiID l_Id = window->GetID(p_Text.c_str());

      const ImVec2 l_Spacing{10.0f, 8.0f};
      const float l_TextIconSpacing = 7.0f;
      const float l_SublineSpacing = 2.0f;

      const ImVec2 l_Position = ImGui::GetCursorScreenPos();
      const float l_Width = ImGui::GetContentRegionAvail().x;

      // Content goes to channel 1 so the background (channel 0)
      // can be drawn behind it once the final height is known
      ImDrawList *l_DrawList = window->DrawList;
      l_DrawList->ChannelsSplit(2);
      l_DrawList->ChannelsSetCurrent(1);

      ImGui::PushFont(Fonts::UI(20.0f, Fonts::Weight::Medium));

      const ImVec2 l_TitleSize = ImGui::CalcTextSize(p_Text.c_str());
      float l_ContentX = l_Position.x + l_Spacing.x;

      if (p_Icon != nullptr) {
        const ImVec2 l_IconSize = ImGui::CalcTextSize(p_Icon);

        const float l_IconOffsetY = 2.0f;

        ImGui::PushStyleColor(
            ImGuiCol_Text,
            color_to_imvec4(Math::Color(p_IconColor.r, p_IconColor.g,
                                        p_IconColor.b, 1.0f)));
        ImGui::RenderText(
            ImVec2(l_ContentX,
                   l_Position.y + l_Spacing.y + l_IconOffsetY),
            p_Icon);
        ImGui::PopStyleColor();
        l_ContentX += l_IconSize.x + l_TextIconSpacing;
      }

      const float l_ContentMaxX =
          l_Position.x + l_Width - l_Spacing.x;
      ImGui::PushClipRect(l_Position, ImVec2(l_ContentMaxX, FLT_MAX),
                          true);
      ImGui::RenderText(
          ImVec2(l_ContentX, l_Position.y + l_Spacing.y),
          p_Text.c_str());
      ImGui::PopClipRect();

      ImGui::PopFont();

      float l_ContentBottom =
          l_Position.y + l_Spacing.y + l_TitleSize.y;

      if (p_Subline) {
        ImGui::SetCursorScreenPos(
            ImVec2(l_ContentX, l_ContentBottom + l_SublineSpacing));

        ImGui::PushID(l_Id);
        ImGui::PushTextWrapPos(l_ContentMaxX - window->Pos.x +
                               window->Scroll.x);
        ImGui::BeginGroup();
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            color_to_imvec4(theme_get_current().subtext));
        p_Subline();
        ImGui::PopStyleColor();
        ImGui::EndGroup();
        ImGui::PopTextWrapPos();
        ImGui::PopID();

        l_ContentBottom =
            LOW_MATH_MAX(l_ContentBottom, ImGui::GetItemRectMax().y);
      }

      const ImRect bb(l_Position,
                      ImVec2(l_Position.x + l_Width,
                             l_ContentBottom + l_Spacing.y));

      ImGui::SetCursorScreenPos(l_Position);
      ImGui::ItemSize(bb);
      if (!ImGui::ItemAdd(bb, l_Id)) {
        l_DrawList->ChannelsMerge();
        return false;
      }

      // Submitted after the subline, so interactive widgets inside
      // it take hover/click priority over the button itself
      bool l_Hovered = false;
      bool l_Held = false;
      const bool l_Pressed =
          ImGui::ButtonBehavior(bb, l_Id, &l_Hovered, &l_Held);

      const ImU32 l_BorderColor =
          color_to_imcolor(theme_get_current().buttonBorder);
      const ImU32 l_BackgroundColor =
          p_Selected
              ? color_to_imcolor(theme_get_current().buttonHover)
          : l_Held
              ? color_to_imcolor(theme_get_current().buttonActive)
          : l_Hovered
              ? color_to_imcolor(theme_get_current().buttonHover)
              : color_to_imcolor(theme_get_current().button);

      const float l_Rounding = 3.0f;

      l_DrawList->ChannelsSetCurrent(0);
      l_DrawList->AddRectFilled(bb.Min, bb.Max, l_BackgroundColor,
                                l_Rounding);
      l_DrawList->AddRect(bb.Min, bb.Max, l_BorderColor, l_Rounding,
                          0, 1.0f);
      l_DrawList->ChannelsMerge();

      return l_Pressed;
    }

    bool AddButton(bool p_Disabled)
    {
      return Button("Add", p_Disabled, LOW_GUI_ICON_ADD,
                    theme_get_current().add);
    }

    bool AddButton(const char *p_Label, bool p_Disabled)
    {
      return Button(p_Label, p_Disabled, LOW_GUI_ICON_ADD,
                    theme_get_current().add);
    }

    bool EditButton(bool p_Disabled)
    {
      return Button("Edit", p_Disabled, ICON_LC_PENCIL,
                    theme_get_current().edit);
    }
    bool EditButton(const char *p_Label, bool p_Disabled)
    {
      return Button(p_Label, p_Disabled, ICON_LC_PENCIL,
                    theme_get_current().edit);
    }

    bool SaveButton(bool p_Disabled)
    {
      return Button("Save", p_Disabled, LOW_GUI_ICON_SAVE,
                    theme_get_current().save);
    }

    bool ClearButton(bool p_Disabled)
    {
      return Button("Clear", p_Disabled, LOW_GUI_ICON_CLEAR,
                    theme_get_current().clear);
    }

    bool DeleteButton(bool p_Disabled)
    {
      return Button("Delete", p_Disabled, LOW_GUI_ICON_DELETE,
                    theme_get_current().remove);
    }

    bool ToggleButtonSimple(const char *p_Label, bool *p_Value)
    {
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems)
        return false;

      ImGuiStyle &style = ImGui::GetStyle();
      ImGuiContext &g = *ImGui::GetCurrentContext();

      const float rounding = 4.0f;
      const float circle_radius = 6.0f;
      const float spacing = 8.0f;

      const char *label = *p_Value ? "ON" : "OFF";
      ImVec2 text_size = ImGui::CalcTextSize("OFF");

      ImVec2 l_IconSize{15.0f, 15.0f};
      const float l_TextIconSpacing = 7.0f;
      const ImVec2 l_Spacing{10.0f, 5.0f};

      float width = l_Spacing.x * 2 + circle_radius * 2 +
                    l_TextIconSpacing + text_size.x;
      float height = text_size.y + (l_Spacing.y * 2);

      ImVec2 pos = ImGui::GetCursorScreenPos();
      ImVec2 size = ImVec2(width, height);
      ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));
      ImGui::ItemSize(bb);
      ImGuiID button_id = window->GetID(p_Label);

      if (!ImGui::ItemAdd(bb, button_id))
        return false;

      bool hovered, held;
      bool pressed =
          ImGui::ButtonBehavior(bb, button_id, &hovered, &held);

      if (pressed)
        *p_Value = !*p_Value;

      // Colors
      ImU32 border_col =
          color_to_imcolor(theme_get_current().buttonBorder);
      ImU32 bg_col =
          held ? color_to_imcolor(theme_get_current().buttonActive)
          : hovered
              ? color_to_imcolor(theme_get_current().buttonHover)
              : color_to_imcolor(theme_get_current().button);
      ImU32 circle_col =
          *p_Value ? color_to_imcolor(theme_get_current().success)
                   : color_to_imcolor(theme_get_current().error);

      // Draw background + border
      window->DrawList->AddRectFilled(bb.Min, bb.Max, bg_col,
                                      rounding);
      window->DrawList->AddRect(bb.Min, bb.Max, border_col, rounding,
                                0, 1.0f);

      // Draw colored circle
      ImVec2 circle_center =
          ImVec2(pos.x + l_Spacing.x + circle_radius,
                 1.0f + pos.y + height * 0.5f);
      window->DrawList->AddCircleFilled(circle_center, circle_radius,
                                        circle_col, 16);

      // Draw ON/OFF text
      ImVec2 text_pos =
          ImVec2(circle_center.x + circle_radius + spacing,
                 pos.y + (height - text_size.y) * 0.5f);
      window->DrawList->AddText(
          text_pos, color_to_imcolor(theme_get_current().text),
          label);

      return pressed;
    }
  } // namespace Gui
} // namespace Low
