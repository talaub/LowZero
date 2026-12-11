#include <stdlib.h>

#include "LowGui.h"
#include "LowGuiThemes.h"
#include "LowGuiFonts.h"
#include "LowGuiIcons.h"

#include "imgui_internal.h"

#include "LowMathVectorUtil.h"

#define LOW_GUI_SPACING 8.0f
#define LOW_GUI_LABEL_WIDTH_REL 0.27f
#define LOW_GUI_LABEL_HEIGHT_ABS 20.0f

void *operator new[](size_t size, const char *pName, int flags,
                     unsigned debugFlags, const char *file, int line)
{
  return malloc(size);
}

void *operator new[](size_t size, size_t alignment,
                     size_t alignmentOffset, const char *pName,
                     int flags, unsigned debugFlags, const char *file,
                     int line)
{
  return malloc(size);
}
namespace Low {
  namespace Gui {

    void Heading2(const char *p_Text)
    {
      ImGui::PushFont(Gui::Fonts::UI());
      ImGui::TextWrapped(p_Text);
      ImGui::PopFont();
    }

    void SectionHeader(const char *p_Icon, const char *p_Title)
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::Dummy(ImVec2(0.0f, 10.0f));
      ImGui::PushFont(
          Gui::Fonts::UI(12.0f, Gui::Fonts::Weight::Bold));
      ImGui::PushStyleColor(ImGuiCol_Text,
                            Gui::color_to_imvec4(l_Theme.subtext));
      ImGui::TextUnformatted(p_Icon);
      ImGui::SameLine(0.0f, 6.0f);
      ImGui::TextUnformatted(p_Title);
      ImGui::PopStyleColor();
      ImGui::PopFont();

      const ImVec2 l_LineStart = ImGui::GetCursorScreenPos();
      ImGui::GetWindowDrawList()->AddLine(
          l_LineStart,
          ImVec2(l_LineStart.x + ImGui::GetContentRegionAvail().x,
                 l_LineStart.y),
          ImGui::GetColorU32(Gui::color_to_imvec4(l_Theme.border)));
      ImGui::Dummy(ImVec2(0.0f, 6.0f));
    }

    static bool drag_float(const char *label, float *value,
                           float width, float v_speed = 1.0f,
                           float v_min = 0.0f, float v_max = 0.0f)
    {
      ImGui::PushID(
          label); // Ensure unique ID if using this multiple times

      // Get cursor position and input box size to draw the
      // background behind it
      ImVec2 cursor_pos = ImGui::GetCursorScreenPos();
      ImVec2 widget_size = ImVec2(
          width,
          ImGui::GetFrameHeight()); // Customize width as needed

      // Draw background with custom corner rounding
      ImDrawList *draw_list = ImGui::GetWindowDrawList();
      ImVec4 bg_color = Gui::color_to_imvec4(
          Gui::theme_get_current().input); // Customize color here

      const float l_BorderThickness = 2.0f;

      /*
      draw_list->AddRectFilled(
          cursor_pos - ImVec2{l_BorderThickness, l_BorderThickness},
          ImVec2(cursor_pos.x + widget_size.x,
                 cursor_pos.y + widget_size.y) +
              ImVec2{l_BorderThickness, l_BorderThickness},
          ImGui::GetColorU32(
              color_to_imvec4(theme_get_current().header)),
          2.0f, // Rounding amount
          ImDrawFlags_RoundCornersRight
          // corners
      );
      */
      draw_list->AddRectFilled(cursor_pos,
                               ImVec2(cursor_pos.x + widget_size.x,
                                      cursor_pos.y + widget_size.y),
                               ImGui::GetColorU32(bg_color),
                               2.0f, // Rounding amount
                               ImDrawFlags_RoundCornersRight
                               // corners
      );

      // Style the input itself to remove its own rounding and
      // padding
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,
                          0.0f); // Remove rounding from input
      ImGui::PushStyleColor(
          ImGuiCol_FrameBg,
          ImVec4(0, 0, 0,
                 0)); // Make input box background transparent

      // Draw the DragFloat on top of the custom background
      ImGui::SetCursorScreenPos(cursor_pos); // Reset cursor position
      ImGui::PushItemWidth(width);
      bool ret = ImGui::DragFloat("##value", value, v_speed, v_min,
                                  v_max, "%.2f");
      ImGui::PopItemWidth();

      ImGui::PopStyleVar();   // Restore rounding
      ImGui::PopStyleColor(); // Restore background color
      ImGui::PopID();

      return ret;
    }

    static bool input_text(const char *label, char *value,
                           int valuelength)
    {
      ImGui::PushID(
          label); // Ensure unique ID if using this multiple times

      // Get cursor position and input box size to draw the
      // background behind it
      ImVec2 cursor_pos = ImGui::GetCursorScreenPos();
      ImVec2 widget_size = ImVec2(
          200.0f,
          ImGui::GetFrameHeight()); // Customize width as needed

      // Draw background with custom corner rounding
      ImDrawList *draw_list = ImGui::GetWindowDrawList();
      ImVec4 bg_color = Gui::color_to_imvec4(
          Gui::theme_get_current().input); // Customize color here
      draw_list->AddRectFilled(
          cursor_pos,
          ImVec2(cursor_pos.x + widget_size.x,
                 cursor_pos.y + widget_size.y),
          ImGui::GetColorU32(bg_color),
          2.0f,                         // Rounding amount
          ImDrawFlags_RoundCornersRight // Only round the right
                                        // corners
      );

      // Style the input itself to remove its own rounding and
      // padding
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,
                          0.0f); // Remove rounding from input
      ImGui::PushStyleColor(
          ImGuiCol_FrameBg,
          ImVec4(0, 0, 0,
                 0)); // Make input box background transparent

      // Draw the DragFloat on top of the custom background
      ImGui::SetCursorScreenPos(cursor_pos); // Reset cursor position
      // ImGui::PushItemWidth(width);
      bool ret = ImGui::InputText("##value", value, valuelength);
      // ImGui::PopItemWidth();

      ImGui::PopStyleVar();   // Restore rounding
      ImGui::PopStyleColor(); // Restore background color
      ImGui::PopID();

      return ret;
    }

    static void
    draw_single_letter_label(Util::String p_Label, ImColor p_Color,
                             float p_Width = 16.0f,
                             ImVec2 p_IconOffset = ImVec2(0.0f, 0.0f))
    {
      using namespace ImGui;

      ImDrawList *l_DrawList = GetWindowDrawList();
      ImVec2 l_Pos = GetCursorScreenPos();

      /*
            l_DrawList->AddCircleFilled({l_Pos.x + l_CircleSize
         / 2.0f, l_Pos.y + (l_CircleSize / 2.0f)
         + 5.0f}, l_CircleSize, p_Color);
      */

      l_DrawList->AddRectFilled(l_Pos, l_Pos + ImVec2(p_Width, 23),
                                p_Color, 2.0f,
                                ImDrawFlags_RoundCornersLeft);

      SetCursorScreenPos({l_Pos.x + 3.0f + p_IconOffset.x,
                          l_Pos.y + 2.0f + p_IconOffset.y});
      Text(p_Label.c_str());
      SetCursorScreenPos({l_Pos.x + p_Width - 1.0f, l_Pos.y});
    }

    static bool draw_single_coefficient_editor(
        Util::String p_Label, ImColor p_Color, float *p_Value,
        float p_Width, float p_Margin, bool p_Break)
    {
      // Width for this field
      ImGui::SetNextItemWidth(p_Width);

      // Invisible label keeps IDs unique without text
      Util::String l_Id = "##" + p_Label;

      // Draw the float input
      bool l_Changed =
          ImGui::DragFloat(l_Id.c_str(), p_Value, 0.2f, 0.0f, 0.0f);

      // Paint the left color strip using the last item's rect.
      // No cursor movement—pure overlay.
      {
        ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
        const ImVec2 l_Min = ImGui::GetItemRectMin();
        const ImVec2 l_Max = ImGui::GetItemRectMax();

        const float l_StripWidth = 4.0f;
        ImVec2 l_StripMin = ImVec2(l_Min.x, l_Min.y);
        ImVec2 l_StripMax = ImVec2(l_Min.x + l_StripWidth, l_Max.y);

        // Round only the left corners so it blends with frame
        // rounding
        l_DrawList->AddRectFilled(l_StripMin, l_StripMax, p_Color,
                                  2.0f, ImDrawFlags_RoundCornersLeft);
      }

      // If this is not the last field in the row, keep items on the
      // same line
      if (!p_Break) {
        ImGui::SameLine(0.0f, p_Margin);
      }

      return l_Changed;
    }

    static bool draw_single_coefficient_editor(Util::String p_Label,
                                               ImColor p_Color,
                                               float *p_Value,
                                               float p_Width,
                                               bool p_Break)
    {
      return draw_single_coefficient_editor(p_Label, p_Color, p_Value,
                                            p_Width, 0.0f, p_Break);
    }

    static bool draw_single_coefficient_editor(Util::String p_Label,
                                               ImColor p_Color,
                                               float *p_Value,
                                               float p_Width,
                                               float p_Margin)
    {
      return draw_single_coefficient_editor(p_Label, p_Color, p_Value,
                                            p_Width, p_Margin, false);
    }

    static bool draw_single_coefficient_editor(Util::String p_Label,
                                               ImColor p_Color,
                                               float *p_Value,
                                               float p_Width)
    {
      return draw_single_coefficient_editor(p_Label, p_Color, p_Value,
                                            p_Width, 0.0f, true);
    }

    bool Vector2Edit(Math::Vector2 &p_Vector, float p_MaxWidth)
    {
      float l_FullWidth = ImGui::GetContentRegionAvail().x;
      if (p_MaxWidth > 0.0f) {
        l_FullWidth = p_MaxWidth;
      }

      const float l_Spacing = LOW_GUI_SPACING;
      const float l_Width = (l_FullWidth - l_Spacing) / 2.0f;

      bool l_Changed = false;
      Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::BeginGroup();

      l_Changed |= draw_single_coefficient_editor(
          "X", Gui::color_to_imcolor(l_Theme.coords0), &p_Vector.x,
          l_Width, l_Spacing, false);

      l_Changed |= draw_single_coefficient_editor(
          "Y", Gui::color_to_imcolor(l_Theme.coords1), &p_Vector.y,
          l_Width, 0.0f, true);

      ImGui::EndGroup();

      return l_Changed;
    }

    bool Vector3Edit(Math::Vector3 &p_Vector, float p_MaxWidth)
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();
      const float l_Scale = 1.0f;
      ImFont *l_Font = Gui::Fonts::UI(19.0f * l_Scale,
                                      Gui::Fonts::Weight::Regular);

      float l_FullWidth = ImGui::CalcItemWidth();
      if (p_MaxWidth > 0.0f) {
        l_FullWidth = p_MaxWidth;
      }

      ImGui::BeginGroup();
      ImGui::PushFont(l_Font);

      ImGuiStyle &l_Style = ImGui::GetStyle();
      const float l_TargetFrameHeight = 27.0f * l_Scale;
      const float l_Rounding = 4.0f * l_Scale;
      const float l_BorderSize = 1.0f;
      const float l_TextLineHeight = ImGui::GetTextLineHeight();
      float l_PadY = 0.0f;
      if (l_TargetFrameHeight > l_TextLineHeight) {
        l_PadY = (l_TargetFrameHeight - l_TextLineHeight) * 0.5f;
      }

      ImGui::PushStyleVar(
          ImGuiStyleVar_FramePadding,
          ImVec2(l_Style.FramePadding.x * l_Scale, l_PadY));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,
                          ImVec2(0.0f, 0.0f));

      ImGui::PushStyleColor(ImGuiCol_FrameBg,
                            Gui::color_to_imvec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,
                            Gui::color_to_imvec4(l_Theme.inputHover));
      ImGui::PushStyleColor(
          ImGuiCol_FrameBgActive,
          Gui::color_to_imvec4(l_Theme.inputActive));
      ImGui::PushStyleColor(ImGuiCol_Border,
                            Gui::color_to_imvec4(l_Theme.button));

      bool l_Changed = false;
      const float l_ChannelWidth =
          LOW_MATH_MAX(38.0f * l_Scale, l_FullWidth / 3.0f);
      const float l_FrameHeight = l_TargetFrameHeight;
      const float l_FrameWidth = l_ChannelWidth * 3.0f;

      ImVec2 l_FrameMin = ImGui::GetCursorScreenPos();
      ImVec2 l_FrameMax(l_FrameMin.x + l_FrameWidth,
                        l_FrameMin.y + l_FrameHeight);
      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
      const ImU32 l_InputColor = Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_BorderColor =
          Gui::color_to_imcolor(l_Theme.button);
      const ImU32 l_DividerColor =
          Gui::color_to_imcolor(l_Theme.subtext);
      const ImU32 l_ChannelColors[3] = {
          Gui::color_to_imcolor(l_Theme.coords0),
          Gui::color_to_imcolor(l_Theme.coords1),
          Gui::color_to_imcolor(l_Theme.coords2)};
      float *l_Values[3] = {&p_Vector.x, &p_Vector.y, &p_Vector.z};
      const char *l_Ids[3] = {"##X", "##Y", "##Z"};

      l_DrawList->AddRectFilled(l_FrameMin, l_FrameMax, l_InputColor,
                                l_Rounding);

      for (int i = 0; i < 3; ++i) {
        if (i > 0) {
          ImGui::SameLine(0.0f, 0.0f);
        }

        ImGui::SetNextItemWidth(l_ChannelWidth);
        if (ImGui::DragFloat(l_Ids[i], l_Values[i], 0.2f, 0.0f, 0.0f,
                             "%.3f")) {
          l_Changed = true;
        }

        ImVec2 l_ItemMin = ImGui::GetItemRectMin();
        ImVec2 l_ItemMax = ImGui::GetItemRectMax();
        const float l_StripMinX =
            l_ItemMin.x + (i > 0 ? l_BorderSize : 0.0f);
        l_DrawList->PushClipRect(l_ItemMin, l_ItemMax, true);
        l_DrawList->AddRectFilled(
            ImVec2(l_StripMinX, l_ItemMin.y + (3.0f * l_Scale)),
            ImVec2(l_ItemMin.x + (4.0f * l_Scale),
                   l_ItemMax.y - (3.0f * l_Scale)),
            l_ChannelColors[i], 2.0f * l_Scale,
            ImDrawFlags_RoundCornersRight);
        l_DrawList->PopClipRect();
      }

      l_DrawList->AddRect(l_FrameMin, l_FrameMax, l_BorderColor,
                          l_Rounding, 0, l_BorderSize);
      for (int i = 1; i < 3; ++i) {
        const float l_DividerX =
            l_FrameMin.x + (l_ChannelWidth * static_cast<float>(i));
        l_DrawList->AddLine(
            ImVec2(l_DividerX, l_FrameMin.y + (3.0f * l_Scale)),
            ImVec2(l_DividerX, l_FrameMax.y - (3.0f * l_Scale)),
            l_DividerColor, l_BorderSize);
      }

      ImGui::PopStyleColor(4);
      ImGui::PopStyleVar(4);
      ImGui::PopFont();
      ImGui::EndGroup();

      return l_Changed;
    }

    bool Vector4Edit(Math::Vector4 &p_Vector, float p_MaxWidth)
    {
      float l_FullWidth = ImGui::GetContentRegionAvail().x;
      if (p_MaxWidth > 0.0f) {
        l_FullWidth = p_MaxWidth;
      }

      const float l_Spacing = LOW_GUI_SPACING;
      const float l_Width = (l_FullWidth - (l_Spacing * 3.0f)) / 4.0f;
      bool l_Changed = false;
      Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::BeginGroup();

      l_Changed |= draw_single_coefficient_editor(
          "X", Gui::color_to_imcolor(l_Theme.coords0), &p_Vector.x,
          l_Width, l_Spacing, false);
      l_Changed |= draw_single_coefficient_editor(
          "Y", Gui::color_to_imcolor(l_Theme.coords1), &p_Vector.y,
          l_Width, l_Spacing, false);
      l_Changed |= draw_single_coefficient_editor(
          "Z", Gui::color_to_imcolor(l_Theme.coords2), &p_Vector.z,
          l_Width, l_Spacing, false);
      l_Changed |= draw_single_coefficient_editor(
          "W", IM_COL32(173, 118, 255, 255), &p_Vector.w, l_Width,
          0.0f, true);

      ImGui::EndGroup();

      return l_Changed;
    }

    bool EulerEdit(Math::Quaternion &p_Quaternion, float p_MaxWidth)
    {
      Math::Vector3 l_EulerAngles =
          Math::VectorUtil::to_euler(p_Quaternion);
      if (!Vector3Edit(l_EulerAngles, p_MaxWidth)) {
        return false;
      }

      p_Quaternion = Math::VectorUtil::from_euler(l_EulerAngles);
      return true;
    }

    Util::String FileExplorer()
    {
      return "";
    }

    bool spinner(const char *label, float radius, int thickness,
                 Math::Color p_Color)
    {
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems)
        return false;

      ImGuiContext &g = *GImGui;
      const ImGuiStyle &style = g.Style;
      const ImGuiID id = window->GetID(label);

      ImVec2 pos = window->DC.CursorPos;
      ImVec2 size((radius) * 2, (radius + style.FramePadding.y) * 2);

      const ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));
      ImGui::ItemSize(bb, style.FramePadding.y);
      if (!ImGui::ItemAdd(bb, id))
        return false;

      // Render
      window->DrawList->PathClear();

      int num_segments = 30;
      int start = abs(ImSin(g.Time * 1.8f) * (num_segments - 5));

      const float a_min =
          IM_PI * 2.0f * ((float)start) / (float)num_segments;
      const float a_max = IM_PI * 2.0f * ((float)num_segments - 3) /
                          (float)num_segments;

      const ImVec2 centre = ImVec2(
          pos.x + radius, pos.y + radius + style.FramePadding.y);

      for (int i = 0; i < num_segments; i++) {
        const float a = a_min + ((float)i / (float)num_segments) *
                                    (a_max - a_min);
        window->DrawList->PathLineTo(
            ImVec2(centre.x + ImCos(a + g.Time * 8) * radius,
                   centre.y + ImSin(a + g.Time * 8) * radius));
      }

      window->DrawList->PathStroke(
          IM_COL32(p_Color.x * 255, p_Color.y * 255, p_Color.z * 255,
                   p_Color.a * 255),
          false, thickness);
      return false;
    }

    static bool draw_text_field_with_icon(Util::String p_Label,
                                          Util::String p_Icon,
                                          ImColor p_Color,
                                          char *p_Value, int p_Length,
                                          ImVec2 p_IconOffset)
    {
      using namespace ImGui;

      ImVec2 l_Pos = GetCursorScreenPos();
      ImGui::PushFont(Gui::Fonts::UI());
      draw_single_letter_label(p_Icon, p_Color, 22.0f, p_IconOffset);
      ImGui::PopFont();

      bool l_Changed = false;

      Util::String l_Label = "##" + p_Label;

      if (input_text(l_Label.c_str(), p_Value, p_Length)) {
        l_Changed = true;
      }

      // if (!p_Break) {
      // SetCursorScreenPos({l_Pos.x + p_Width + p_Margin,
      // l_Pos.y});
      //}

      return l_Changed;
    }

    bool SearchField(Util::String p_Label, char *p_SearchString,
                     int p_Length, ImVec2 p_IconOffset,
                     float p_Width)
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();

      const float rounding = 15.0f;
      const float icon_padding = 8.0f;
      const float spacing = 4.0f;
      const float frame_height = 27.0f;

      ImVec2 pos = ImGui::GetCursorScreenPos();
      const float l_Width = p_Width > 0.0f
                                ? p_Width
                                : ImGui::GetContentRegionAvail().x;
      ImVec2 total_size = ImVec2(l_Width, frame_height);

      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems)
        return false;

      ImGui::ItemSize(total_size);
      ImGuiID id = window->GetID(p_Label.c_str());
      ImRect bb(pos,
                ImVec2(pos.x + total_size.x, pos.y + total_size.y));
      if (!ImGui::ItemAdd(bb, id))
        return false;

      ImU32 bg_col = ImGui::IsItemHovered()
                         ? Gui::color_to_imcolor(l_Theme.input)
                         : Gui::color_to_imcolor(l_Theme.input);
      ImU32 border_col = Gui::color_to_imcolor(l_Theme.button);

      // Background + border
      window->DrawList->AddRectFilled(bb.Min, bb.Max, bg_col,
                                      rounding);
      window->DrawList->AddRect(bb.Min, bb.Max, border_col, rounding,
                                0, 1.0f);

      // Position icon
      ImGui::SetCursorScreenPos(
          ImVec2(pos.x + icon_padding,
                 pos.y + (frame_height - ImGui::GetTextLineHeight()) *
                             0.5f));
      ImGui::TextUnformatted(LOW_GUI_ICON_SEARCH);

      // Position input field
      ImGui::SameLine(0, spacing);
      ImGui::SetCursorPosY(pos.y); // align with background
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleColor(ImGuiCol_FrameBg,
                            IM_COL32(0, 0, 0, 0)); // Transparent
      ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(0, 0, 0, 0));

      const float l_IconWidth =
          ImGui::CalcTextSize(LOW_GUI_ICON_SEARCH).x;

      // Shrink width for input field
      ImGui::PushItemWidth(total_size.x - icon_padding * 2 -
                           l_IconWidth - spacing);

      ImGui::SetCursorScreenPos(
          {pos.x + icon_padding + l_IconWidth, pos.y + 2.0f});
      bool changed =
          ImGui::InputText(p_Label.c_str(), p_SearchString, p_Length);
      ImGui::PopItemWidth();

      ImGui::PopStyleColor(2);
      ImGui::PopStyleVar(2);

      ImGui::SetCursorScreenPos({pos.x, pos.y + total_size.y});

      return changed;
    }

    bool Checkbox(const char *label, bool *v, float p_Scale)
    {
      using namespace ImGui;

      ImGuiWindow *window = GetCurrentWindow();
      if (window->SkipItems)
        return false;

      const float l_Scale = LOW_MATH_MAX(0.75f, p_Scale);
      ImGuiContext &g = *GImGui;
      const ImGuiStyle &style = g.Style;
      const ImGuiID id = window->GetID(label);
      const ImVec2 label_size = CalcTextSize(label, NULL, true);
      const float check_sz =
          label_size.y > 0.0f
              ? (label_size.y + style.FramePadding.y * 0.5f * l_Scale)
              : (GetFrameHeight() * l_Scale);

      const ImRect check_bb(window->DC.CursorPos,
                            window->DC.CursorPos +
                                ImVec2(check_sz, check_sz));
      ItemSize(check_bb, style.FramePadding.y);

      ImRect total_bb = check_bb;
      if (label_size.x > 0)
        SameLine(0, style.ItemInnerSpacing.x);
      const ImRect text_bb(
          window->DC.CursorPos + ImVec2(0, style.FramePadding.y) -
              ImVec2(0, 2),
          window->DC.CursorPos + ImVec2(0, style.FramePadding.y) +
              label_size);
      if (label_size.x > 0) {
        ItemSize(ImVec2(text_bb.GetWidth(), check_bb.GetHeight()),
                 style.FramePadding.y);
        total_bb = ImRect(ImMin(check_bb.Min, text_bb.Min),
                          ImMax(check_bb.Max, text_bb.Max));
      }

      if (!ItemAdd(total_bb, id))
        return false;

      bool hovered, held;
      bool pressed = ButtonBehavior(total_bb, id, &hovered, &held);
      if (pressed)
        *v = !(*v);

      RenderFrame(check_bb.Min, check_bb.Max,
                  GetColorU32((held && hovered)
                                  ? ImGuiCol_FrameBgActive
                              : hovered ? ImGuiCol_FrameBgHovered
                                        : ImGuiCol_FrameBg),
                  true, style.FrameRounding * l_Scale);
      if (*v) {
        const float check_sz =
            ImMin(check_bb.GetWidth(), check_bb.GetHeight());
        const float pad = ImMax(1.0f, (float)(int)(check_sz / 6.0f));
        const ImVec2 pts[] = {
            ImVec2{check_bb.Min.x + pad,
                   check_bb.Min.y +
                       ((check_bb.Max.y - check_bb.Min.y) / 2)},
            ImVec2{check_bb.Min.x +
                       ((check_bb.Max.x - check_bb.Min.x) / 3),
                   check_bb.Max.y - pad * 1.5f},
            ImVec2{check_bb.Max.x - pad, check_bb.Min.y + pad}};
        window->DrawList->AddPolyline(pts, 3,
                                      GetColorU32(ImGuiCol_CheckMark),
                                      false, 2.0f * l_Scale);
      }

      if (label_size.x > 0.0f)
        RenderText(text_bb.GetTL(), label);

      return pressed;
    }

    template <typename T>
    static bool drag_scalar_with_buttons(const char *label,
                                         ImGuiDataType p_DataType,
                                         T *value, float speed, T min,
                                         T max, const char *format,
                                         float p_Scale)
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();
      const float l_Scale = LOW_MATH_MAX(0.75f, p_Scale);
      ImFont *l_Font = Gui::Fonts::UI(19.0f * l_Scale,
                                      Gui::Fonts::Weight::Regular);

      ImGui::BeginGroup();
      ImGui::PushFont(l_Font);

      ImGuiStyle &l_Style = ImGui::GetStyle();
      const float l_TargetFrameHeight = 27.0f * l_Scale;
      const float l_Rounding = 4.0f * l_Scale;
      const float l_BorderSize = 1.0f;
      const float l_TextLineHeight = ImGui::GetTextLineHeight();
      float l_PadY = 0.0f;
      if (l_TargetFrameHeight > l_TextLineHeight) {
        l_PadY = (l_TargetFrameHeight - l_TextLineHeight) * 0.5f;
      }

      ImGui::PushStyleVar(
          ImGuiStyleVar_FramePadding,
          ImVec2(l_Style.FramePadding.x * l_Scale, l_PadY));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, l_Rounding);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,
                          l_BorderSize);
      ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,
                          ImVec2(0.0f, 0.0f));

      ImGui::PushStyleColor(ImGuiCol_FrameBg,
                            Gui::color_to_imvec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,
                            Gui::color_to_imvec4(l_Theme.inputHover));
      ImGui::PushStyleColor(
          ImGuiCol_FrameBgActive,
          Gui::color_to_imvec4(l_Theme.inputActive));
      ImGui::PushStyleColor(ImGuiCol_Border,
                            Gui::color_to_imvec4(l_Theme.button));
      ImGui::PushStyleColor(ImGuiCol_Button,
                            Gui::color_to_imvec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                            Gui::color_to_imvec4(l_Theme.inputHover));
      ImGui::PushStyleColor(
          ImGuiCol_ButtonActive,
          Gui::color_to_imvec4(l_Theme.inputActive));

      bool l_Edited = false;

      const float l_FullWidth = ImGui::CalcItemWidth();
      const float l_ButtonWidth = 28.0f * l_Scale;
      const float l_Spacing = ImGui::GetStyle().ItemInnerSpacing.x;

      // Drag width accounts for two buttons + two inner spacings
      const float l_DragWidth = LOW_MATH_MAX(
          24.0f * l_Scale,
          l_FullWidth - (l_ButtonWidth * 2.0f) - (l_Spacing * 2.0f));

      ImGui::PushID(label);

      const ImVec2 l_FrameMin = ImGui::GetCursorScreenPos();
      const float l_FrameHeight = ImGui::GetFrameHeight();
      const float l_FrameWidth =
          l_DragWidth + (l_ButtonWidth * 2.0f) + (l_Spacing * 2.0f);
      const ImVec2 l_FrameMax(l_FrameMin.x + l_FrameWidth,
                              l_FrameMin.y + l_FrameHeight);
      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
      const ImU32 l_BorderColor =
          Gui::color_to_imcolor(l_Theme.button);
      const float l_DividerX0 = l_FrameMin.x + l_DragWidth;
      const float l_DividerX1 =
          l_FrameMin.x + l_DragWidth + l_ButtonWidth;

      // --- Value drag ---
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      ImGui::SetNextItemWidth(l_DragWidth);
      if (ImGui::DragScalar("##Drag", p_DataType, value, speed, &min,
                            &max, format)) {
        if (min < max)
          *value = ImClamp(*value, min, max);
        l_Edited = true;
      }
      ImGui::PopStyleVar();

      // --- Plus button ---
      ImGui::SameLine(0.0f, l_Spacing);
      ImGui::PushItemFlag(
          ImGuiItemFlags_NoNavDefaultFocus,
          true); // keep nav focus on the drag by default
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      if (ImGui::Button(ICON_LC_PLUS, ImVec2(l_ButtonWidth, 0.0f))) {
        if (*value < (std::numeric_limits<T>::max)()) {
          *value += T(1);
        }
        if (min < max)
          *value = ImClamp(*value, min, max);
        l_Edited = true;
      }

      // --- Minus button (right-rounded) ---
      ImGui::SameLine(0.0f, l_Spacing);
      ImGui::PopStyleVar(2);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      if (ImGui::Button(ICON_LC_MINUS, ImVec2(l_ButtonWidth, 0.0f))) {
        if (*value > (std::numeric_limits<T>::lowest)()) {
          *value -= T(1);
        }
        if (min < max)
          *value = ImClamp(*value, min, max);
        l_Edited = true;
      }
      ImGui::PopStyleVar(2);
      ImGui::PopItemFlag();

      l_DrawList->AddRect(l_FrameMin, l_FrameMax, l_BorderColor,
                          l_Rounding, 0, l_BorderSize);
      l_DrawList->AddLine(ImVec2(l_DividerX0, l_FrameMin.y + 3.0f),
                          ImVec2(l_DividerX0, l_FrameMax.y - 3.0f),
                          l_BorderColor, l_BorderSize);
      l_DrawList->AddLine(ImVec2(l_DividerX1, l_FrameMin.y + 3.0f),
                          ImVec2(l_DividerX1, l_FrameMax.y - 3.0f),
                          l_BorderColor, l_BorderSize);

      ImGui::PopID();
      ImGui::PopStyleColor(7);
      ImGui::PopStyleVar(4);
      ImGui::PopFont();
      ImGui::EndGroup();

      return l_Edited;
    }

    bool DragIntWithButtons(const char *label, int *value, int speed,
                            int min, int max, const char *format,
                            float p_Scale)
    {
      return drag_scalar_with_buttons(label, ImGuiDataType_S32, value,
                                      (float)speed, min, max, format,
                                      p_Scale);
    }

    bool DragFloatWithButtons(const char *label, float *value,
                              float speed, float min, float max,
                              const char *format, float p_Scale)
    {
      return drag_scalar_with_buttons(label, ImGuiDataType_Float,
                                      value, speed, min, max, format,
                                      p_Scale);
    }

    static bool color_input_internal(const char *p_Label,
                                     float *p_Values,
                                     int p_ComponentCount,
                                     float p_Scale)
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();
      const float l_Scale = LOW_MATH_MAX(0.75f, p_Scale);
      ImFont *l_Font = Gui::Fonts::UI(19.0f * l_Scale,
                                      Gui::Fonts::Weight::Regular);

      ImGui::BeginGroup();
      ImGui::PushID(p_Label);
      ImGui::PushFont(l_Font);

      ImGuiStyle &l_Style = ImGui::GetStyle();
      const float l_TargetFrameHeight = 27.0f * l_Scale;
      const float l_Rounding = 4.0f * l_Scale;
      const float l_BorderSize = 1.0f;
      const float l_TextLineHeight = ImGui::GetTextLineHeight();
      float l_PadY = 0.0f;
      if (l_TargetFrameHeight > l_TextLineHeight) {
        l_PadY = (l_TargetFrameHeight - l_TextLineHeight) * 0.5f;
      }

      ImGui::PushStyleVar(
          ImGuiStyleVar_FramePadding,
          ImVec2(l_Style.FramePadding.x * l_Scale, l_PadY));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,
                          ImVec2(0.0f, 0.0f));

      ImGui::PushStyleColor(ImGuiCol_FrameBg,
                            Gui::color_to_imvec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,
                            Gui::color_to_imvec4(l_Theme.inputHover));
      ImGui::PushStyleColor(
          ImGuiCol_FrameBgActive,
          Gui::color_to_imvec4(l_Theme.inputActive));
      ImGui::PushStyleColor(ImGuiCol_Border,
                            Gui::color_to_imvec4(l_Theme.button));

      bool l_Edited = false;
      const float l_FullWidth = ImGui::CalcItemWidth();
      const float l_SwatchWidth = 36.0f * l_Scale;
      const float l_FrameHeight = l_TargetFrameHeight;
      const float l_ChannelWidth = LOW_MATH_MAX(
          38.0f * l_Scale, (l_FullWidth - l_SwatchWidth) /
                               LOW_MATH_MAX(1, p_ComponentCount));
      const float l_FrameWidth =
          l_SwatchWidth + (l_ChannelWidth * p_ComponentCount);

      ImVec2 l_FrameMin = ImGui::GetCursorScreenPos();
      ImVec2 l_FrameMax(l_FrameMin.x + l_FrameWidth,
                        l_FrameMin.y + l_FrameHeight);
      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
      const ImU32 l_InputColor = Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_BorderColor =
          Gui::color_to_imcolor(l_Theme.button);
      const ImU32 l_TextMutedColor =
          Gui::color_to_imcolor(l_Theme.subtext);

      l_DrawList->AddRectFilled(l_FrameMin, l_FrameMax, l_InputColor,
                                l_Rounding);

      if (ImGui::InvisibleButton(
              "##swatch", ImVec2(l_SwatchWidth, l_FrameHeight))) {
        ImGui::OpenPopup("picker");
      }

      ImVec2 l_SwatchMin = ImGui::GetItemRectMin();
      ImVec2 l_SwatchMax = ImGui::GetItemRectMax();
      ImVec2 l_ChipMin(l_SwatchMin.x + (7.0f * l_Scale),
                       l_SwatchMin.y + (5.0f * l_Scale));
      ImVec2 l_ChipMax(l_SwatchMax.x - (7.0f * l_Scale),
                       l_SwatchMax.y - (5.0f * l_Scale));
      ImU32 l_Color = ImGui::ColorConvertFloat4ToU32(
          ImVec4(p_Values[0], p_Values[1], p_Values[2],
                 p_ComponentCount == 4 ? p_Values[3] : 1.0f));
      l_DrawList->AddRectFilled(l_ChipMin, l_ChipMax, l_Color,
                                3.0f * l_Scale);
      l_DrawList->AddRect(l_ChipMin, l_ChipMax, l_BorderColor,
                          3.0f * l_Scale, 0, l_BorderSize);

      const char *l_Labels[4] = {"%.2f", "%.2f", "%.2f", "%.2f"};
      const char *l_Ids[4] = {"##R", "##G", "##B", "##A"};
      const ImU32 l_ChannelColors[4] = {
          Gui::color_to_imcolor(l_Theme.coords0),
          Gui::color_to_imcolor(l_Theme.coords1),
          Gui::color_to_imcolor(l_Theme.coords2),
          Gui::color_to_imcolor(l_Theme.coords3)};

      for (int i = 0; i < p_ComponentCount; ++i) {
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetNextItemWidth(l_ChannelWidth);
        if (ImGui::DragFloat(l_Ids[i], &p_Values[i], 0.01f, 0.0f,
                             1.0f, l_Labels[i])) {
          p_Values[i] = ImClamp(p_Values[i], 0.0f, 1.0f);
          l_Edited = true;
        }

        ImVec2 l_ItemMin = ImGui::GetItemRectMin();
        ImVec2 l_ItemMax = ImGui::GetItemRectMax();
        const float l_StripMinX =
            l_ItemMin.x + (i > 0 ? l_BorderSize : 0.0f);
        l_DrawList->PushClipRect(l_ItemMin, l_ItemMax, true);
        l_DrawList->AddRectFilled(
            ImVec2(l_StripMinX, l_ItemMin.y + (3.0f * l_Scale)),
            ImVec2(l_ItemMin.x + (4.0f * l_Scale),
                   l_ItemMax.y - (3.0f * l_Scale)),
            l_ChannelColors[i], 2.0f * l_Scale,
            ImDrawFlags_RoundCornersRight);
        l_DrawList->PopClipRect();
      }

      if (ImGui::BeginPopup("picker")) {
        ImGuiColorEditFlags l_Flags =
            ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoSmallPreview;
        if (p_ComponentCount == 4) {
          l_Flags |= ImGuiColorEditFlags_AlphaBar;
          if (ImGui::ColorPicker4("##picker", p_Values, l_Flags)) {
            l_Edited = true;
          }
        } else {
          if (ImGui::ColorPicker3("##picker", p_Values, l_Flags)) {
            l_Edited = true;
          }
        }
        ImGui::EndPopup();
      }

      for (int i = 0; i < p_ComponentCount; ++i) {
        p_Values[i] = ImClamp(p_Values[i], 0.0f, 1.0f);
      }

      l_DrawList->AddRect(l_FrameMin, l_FrameMax, l_BorderColor,
                          l_Rounding, 0, l_BorderSize);
      for (int i = 0; i < p_ComponentCount; ++i) {
        float l_DividerX = l_FrameMin.x + l_SwatchWidth +
                           (l_ChannelWidth * static_cast<float>(i));
        l_DrawList->AddLine(
            ImVec2(l_DividerX, l_FrameMin.y + (3.0f * l_Scale)),
            ImVec2(l_DividerX, l_FrameMax.y - (3.0f * l_Scale)),
            i == 0 ? l_BorderColor : l_TextMutedColor, l_BorderSize);
      }

      ImGui::PopStyleColor(4);
      ImGui::PopStyleVar(4);
      ImGui::PopFont();
      ImGui::PopID();
      ImGui::EndGroup();

      return l_Edited;
    }

    bool ColorRGBInput(const char *p_Label, Math::ColorRGB *p_Value,
                       float p_Scale)
    {
      float l_Values[3] = {p_Value->r, p_Value->g, p_Value->b};
      if (!color_input_internal(p_Label, l_Values, 3, p_Scale)) {
        return false;
      }

      p_Value->r = l_Values[0];
      p_Value->g = l_Values[1];
      p_Value->b = l_Values[2];
      return true;
    }

    bool ColorRGBAInput(const char *p_Label, Math::Color *p_Value,
                        float p_Scale)
    {
      float l_Values[4] = {p_Value->r, p_Value->g, p_Value->b,
                           p_Value->a};
      if (!color_input_internal(p_Label, l_Values, 4, p_Scale)) {
        return false;
      }

      p_Value->r = l_Values[0];
      p_Value->g = l_Values[1];
      p_Value->b = l_Values[2];
      p_Value->a = l_Values[3];
      return true;
    }

    // Layout-safe custom buttons that don't move the cursor
    // manually. Optional fixed width ensures consistent layout in
    // rows.

    bool ButtonNoRounding(const char *p_Text,
                          float p_FixedWidth /*=0.0f*/)
    {
      ImGuiStyle &l_Style = ImGui::GetStyle();
      ImDrawList *l_Draw = ImGui::GetWindowDrawList();

      // Compute desired size
      ImVec2 l_TextSize = ImGui::CalcTextSize(p_Text);
      ImVec2 l_Size = ImVec2(
          (p_FixedWidth > 0.0f ? p_FixedWidth : l_TextSize.x + 10.0f),
          ImGui::GetFrameHeight());

      // Consume layout
      bool l_Pressed = ImGui::InvisibleButton(
          Util::String("##").append(p_Text).c_str(), l_Size);

      // Use the actual item rect to draw (layout-safe)
      ImVec2 l_Min = ImGui::GetItemRectMin();
      ImVec2 l_Max = ImGui::GetItemRectMax();

      ImU32 l_Col = ImGui::GetColorU32(
          ImGui::IsItemActive()    ? ImGuiCol_ButtonActive
          : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered
                                   : ImGuiCol_Button);

      l_Draw->AddRectFilled(l_Min, l_Max, l_Col, 0.0f);

      // Center text vertically, pad a bit horizontally
      const float l_PadX = 5.0f;
      ImVec2 l_TextPos(l_Min.x + l_PadX,
                       l_Min.y + (l_Size.y - l_TextSize.y) * 0.5f);
      l_Draw->AddText(l_TextPos, ImGui::GetColorU32(ImGuiCol_Text),
                      p_Text);

      return l_Pressed;
    }

    bool ButtonRounding(const char *p_Text, u32 p_Flags,
                        float p_FixedWidth /*=0.0f*/)
    {
      ImGuiStyle &l_Style = ImGui::GetStyle();
      ImDrawList *l_Draw = ImGui::GetWindowDrawList();

      ImVec2 l_TextSize = ImGui::CalcTextSize(p_Text);
      ImVec2 l_Size = ImVec2(
          (p_FixedWidth > 0.0f ? p_FixedWidth : l_TextSize.x + 10.0f),
          ImGui::GetFrameHeight());

      bool l_Pressed = ImGui::InvisibleButton(
          Util::String("##").append(p_Text).c_str(), l_Size);

      ImVec2 l_Min = ImGui::GetItemRectMin();
      ImVec2 l_Max = ImGui::GetItemRectMax();

      ImU32 l_Col = ImGui::GetColorU32(
          ImGui::IsItemActive()    ? ImGuiCol_ButtonActive
          : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered
                                   : ImGuiCol_Button);

      l_Draw->AddRectFilled(l_Min, l_Max, l_Col,
                            l_Style.FrameRounding, p_Flags);

      const float l_PadX = 5.0f;
      ImVec2 l_TextPos(l_Min.x + l_PadX,
                       l_Min.y + (l_Size.y - l_TextSize.y) * 0.5f);
      l_Draw->AddText(l_TextPos, ImGui::GetColorU32(ImGuiCol_Text),
                      p_Text);

      return l_Pressed;
    }

    bool CollapsingHeaderButton(const char *label, u32 p_Flags,
                                const char *button_label)
    {
      ImGui::PushID(label); // Scope to avoid ID conflicts
      bool is_open = ImGui::CollapsingHeader(label, p_Flags);

      // Calculate header dimensions
      ImVec2 header_min = ImGui::GetItemRectMin();
      ImVec2 header_max = ImGui::GetItemRectMax();
      ImVec2 header_size = ImVec2(header_max.x - header_min.x,
                                  header_max.y - header_min.y);

      // Button size and positioning
      float button_width =
          ImGui::CalcTextSize(button_label).x + 10.0f; // Add padding
      float button_height = ImGui::GetFrameHeight();
      ImVec2 button_pos = ImVec2(header_max.x - button_width -
                                     ImGui::GetStyle().FramePadding.x,
                                 header_min.y);

      // Push clipping rectangle to keep the button inside the
      // header
      ImGui::PushClipRect(header_min, header_max, true);

      // Position and draw the button
      ImGui::SetCursorScreenPos(button_pos);
      if (ImGui::Button(button_label,
                        ImVec2(button_width, button_height))) {
      }

      ImGui::PopClipRect(); // Restore clipping
      ImGui::PopID();

      return is_open;
    }

    void VerticalSeparator(float p_Padding)
    {
      ImGui::Dummy(ImVec2(p_Padding, 0.0f));
      ImGui::SameLine();
      ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
      ImGui::SameLine();
      ImGui::Dummy(ImVec2(p_Padding, 0.0f));
      ImGui::SameLine();
    }

    bool CollapsingHeader(const char *label, ImGuiTreeNodeFlags flags)
    {
      // ImGuiWindow *window = ImGui::GetCurrentWindow();
      // if (window->SkipItems)
      //   return false;
      // ImGuiID id = window->GetID(label);
      // return TreeNodeBehavior(
      //     id, flags | ImGuiTreeNodeFlags_CollapsingHeader,
      //     label);
      return ImGui::CollapsingHeader(label, flags);
    }

    static bool collapsible_header_internal(const char *p_Label,
                                            const char *p_Icon,
                                            Math::Color p_AccentColor,
                                            const char *p_ActionIcon,
                                            bool *p_ActionClicked,
                                            bool p_DefaultOpen)
    {
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      if (window->SkipItems) {
        if (p_ActionClicked) {
          *p_ActionClicked = false;
        }
        return false;
      }

      if (p_ActionClicked) {
        *p_ActionClicked = false;
      }

      Gui::Theme &l_Theme = Gui::theme_get_current();
      ImGuiContext &g = *ImGui::GetCurrentContext();
      ImGuiStyle &style = g.Style;

      const ImGuiID id = window->GetID(p_Label);
      ImGuiStorage *l_Storage = ImGui::GetStateStorage();
      bool *l_Open = l_Storage->GetBoolRef(id, p_DefaultOpen);
      const char *l_LabelEnd = ImGui::FindRenderedTextEnd(p_Label);

      const float l_Height = ImGui::GetFrameHeight();
      const float l_Width = ImGui::GetContentRegionAvail().x;
      const ImVec2 l_Pos = ImGui::GetCursorScreenPos();
      const ImRect l_Bounds(
          l_Pos, ImVec2(l_Pos.x + l_Width, l_Pos.y + l_Height));

      ImGui::ItemSize(l_Bounds, style.FramePadding.y);
      if (!ImGui::ItemAdd(l_Bounds, id)) {
        return *l_Open;
      }

      const char *l_Chevron =
          *l_Open ? ICON_LC_CHEVRON_DOWN : ICON_LC_CHEVRON_RIGHT;
      const ImVec2 l_ChevronSize = ImGui::CalcTextSize(l_Chevron);
      const ImVec2 l_ChevronPos(
          l_Bounds.Max.x - l_ChevronSize.x - 8.0f,
          l_Bounds.Min.y +
              (l_Bounds.GetHeight() - ImGui::GetTextLineHeight()) *
                  0.5f);

      const bool l_HasAction =
          p_ActionIcon != nullptr && p_ActionIcon[0] != '\0';
      const float l_ActionSize = l_Height - 6.0f;
      ImRect l_ActionBounds;
      if (l_HasAction) {
        l_ActionBounds = ImRect(
            ImVec2(l_ChevronPos.x - l_ActionSize - 8.0f,
                   l_Bounds.Min.y + 3.0f),
            ImVec2(l_ChevronPos.x - 8.0f, l_Bounds.Max.y - 3.0f));
      }

      ImRect l_HeaderBounds = l_Bounds;
      l_HeaderBounds.Max.x = l_HasAction ? l_ActionBounds.Min.x - 4.0f
                                         : l_ChevronPos.x - 4.0f;

      bool l_Hovered = false;
      bool l_Held = false;
      const bool l_Pressed = ImGui::ButtonBehavior(
          l_HeaderBounds, id, &l_Hovered, &l_Held);
      if (l_Pressed) {
        *l_Open = !*l_Open;
      }

      bool l_ActionHovered = false;
      bool l_ActionHeld = false;
      bool l_ActionPressed = false;
      if (l_HasAction) {
        l_ActionHovered = ImGui::IsMouseHoveringRect(
            l_ActionBounds.Min, l_ActionBounds.Max, true);
        l_ActionHeld = l_ActionHovered &&
                       ImGui::IsMouseDown(ImGuiMouseButton_Left);
        l_ActionPressed =
            l_ActionHovered &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (l_ActionPressed && p_ActionClicked) {
          *p_ActionClicked = true;
        }
      }

      const ImU32 l_BackgroundColor =
          l_Held      ? Gui::color_to_imcolor(l_Theme.headerActive)
          : l_Hovered ? Gui::color_to_imcolor(l_Theme.headerHover)
                      : Gui::color_to_imcolor(l_Theme.header);
      const ImU32 l_BorderColor =
          Gui::color_to_imcolor(l_Theme.border);
      const ImU32 l_TextColor = Gui::color_to_imcolor(l_Theme.text);
      const ImU32 l_SubtextColor =
          Gui::color_to_imcolor(l_Theme.subtext);
      const ImU32 l_AccentColor =
          Gui::color_to_imcolor(p_AccentColor);

      const float l_Rounding = 3.0f;
      window->DrawList->AddRectFilled(l_Bounds.Min, l_Bounds.Max,
                                      l_BackgroundColor, l_Rounding);
      window->DrawList->AddRect(l_Bounds.Min, l_Bounds.Max,
                                l_BorderColor, l_Rounding, 0, 1.0f);
      window->DrawList->AddRectFilled(
          l_Bounds.Min, ImVec2(l_Bounds.Min.x + 3.0f, l_Bounds.Max.y),
          l_AccentColor, l_Rounding, ImDrawFlags_RoundCornersLeft);

      float l_TextX = l_Bounds.Min.x + 9.0f;
      const float l_TextY =
          l_Bounds.Min.y +
          (l_Bounds.GetHeight() - ImGui::GetTextLineHeight()) * 0.5f;

      if (p_Icon != nullptr && p_Icon[0] != '\0') {
        window->DrawList->AddText(ImVec2(l_TextX, l_TextY),
                                  l_SubtextColor, p_Icon);
        l_TextX += ImGui::CalcTextSize(p_Icon).x + 6.0f;
      }

      window->DrawList->AddText(ImVec2(l_TextX, l_TextY), l_TextColor,
                                p_Label, l_LabelEnd);

      if (l_HasAction) {
        const ImVec2 l_ActionIconSize =
            ImGui::CalcTextSize(p_ActionIcon);
        ImU32 l_ActionIconColor = l_SubtextColor;
        if (l_ActionHovered) {
          l_ActionIconColor = l_SubtextColor;
        }
        if (l_ActionHeld) {
          l_ActionIconColor =
              ImGui::GetColorU32(Gui::color_to_imvec4(l_Theme.text));
        }
        window->DrawList->AddText(
            ImVec2(
                l_ActionBounds.Min.x +
                    (l_ActionBounds.GetWidth() - l_ActionIconSize.x) *
                        0.5f,
                l_ActionBounds.Min.y + (l_ActionBounds.GetHeight() -
                                        l_ActionIconSize.y) *
                                           0.5f),
            l_ActionIconColor, p_ActionIcon);
      }

      window->DrawList->AddText(l_ChevronPos, l_SubtextColor,
                                l_Chevron);

      return *l_Open;
    }

    bool CollapsibleHeader(const char *p_Label, const char *p_Icon,
                           Math::Color p_AccentColor,
                           bool p_DefaultOpen)
    {
      return collapsible_header_internal(p_Label, p_Icon,
                                         p_AccentColor, nullptr,
                                         nullptr, p_DefaultOpen);
    }

    bool CollapsibleHeader(const char *p_Label, const char *p_Icon,
                           Math::Color p_AccentColor,
                           const char *p_ActionIcon,
                           bool *p_ActionClicked, bool p_DefaultOpen)
    {
      return collapsible_header_internal(
          p_Label, p_Icon, p_AccentColor, p_ActionIcon,
          p_ActionClicked, p_DefaultOpen);
    }

    bool InputText(Util::String p_Label, char *p_Text, int p_Length,
                   ImGuiInputTextFlags p_Flags, float p_Scale,
                   ImGuiInputTextCallback p_Callback, void *p_UserData)
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();
      const float l_Scale = LOW_MATH_MAX(0.75f, p_Scale);

      // Target visual height similar to your original (27px).
      // We adapt padding so the final frame height approximates
      // this.
      const float l_TargetFrameHeight = 27.0f * l_Scale;
      const float l_Rounding = 4.0f * l_Scale;
      const float l_BorderSize = 1.0f;
      ImFont *l_Font = Gui::Fonts::UI(19.0f * l_Scale,
                                      Gui::Fonts::Weight::Regular);

      ImGui::BeginGroup();
      ImGui::PushFont(l_Font);

      // Width honors current layout context (columns, tables, etc.)
      const float l_FullWidth = ImGui::CalcItemWidth();
      ImGui::SetNextItemWidth(l_FullWidth);

      // Compute Y padding so the widget reaches ~target height.
      // frame_height ~= text_line_height + 2*pad_y
      const float l_TextLineHeight = ImGui::GetTextLineHeight();
      float l_PadY = 0.0f;
      if (l_TargetFrameHeight > l_TextLineHeight) {
        l_PadY = (l_TargetFrameHeight - l_TextLineHeight) * 0.5f;
      }

      // Style: rounding, border, background + hovered/active
      // variants, border color.
      ImGuiStyle &l_Style = ImGui::GetStyle();
      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                          ImVec2(l_Style.FramePadding.x, l_PadY));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, l_Rounding);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,
                          l_BorderSize);

      // Use your theme colors; reuse input for all three bg states
      // for consistency.
      const ImU32 l_Bg = Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_BgHover = Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_BgActive = Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_Border = Gui::color_to_imcolor(l_Theme.button);

      ImGui::PushStyleColor(ImGuiCol_FrameBg, l_Bg);
      ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, l_BgHover);
      ImGui::PushStyleColor(ImGuiCol_FrameBgActive, l_BgActive);
      ImGui::PushStyleColor(ImGuiCol_Border, l_Border);

      // Invisible label -> stable ID without visible text.
      Util::String l_Id = "##";
      l_Id += p_Label;

      const bool l_Changed = ImGui::InputText(
          l_Id.c_str(), p_Text, (size_t)p_Length, p_Flags,
          p_Callback, p_UserData);

      ImGui::PopStyleColor(4);
      ImGui::PopStyleVar(3);
      ImGui::PopFont();

      ImGui::EndGroup();
      return l_Changed;
    }

    bool InputText(Util::String p_Label, Util::String &p_Text,
                   int p_Length, ImGuiInputTextFlags p_Flags,
                   float p_Scale)
    {
      const int l_BufferLength = LOW_MATH_MAX(1, p_Length);
      Util::List<char> l_TextBuffer;
      l_TextBuffer.resize(l_BufferLength);

      snprintf(l_TextBuffer.data(), l_TextBuffer.size(), "%s",
               p_Text.c_str());

      if (!InputText(p_Label, l_TextBuffer.data(), l_BufferLength,
                     p_Flags, p_Scale)) {
        return false;
      }

      p_Text = l_TextBuffer.data();
      return true;
    }

    bool NameInput(Util::String p_Label, Util::Name &p_Name,
                   int p_Length, ImGuiInputTextFlags p_Flags,
                   float p_Scale)
    {
      char l_TextBuffer[256];
      const int l_BufferLength =
          LOW_MATH_MIN((int)sizeof(l_TextBuffer), p_Length);

      snprintf(l_TextBuffer, sizeof(l_TextBuffer), "%s",
               p_Name.is_valid() ? p_Name.c_str() : "");

      if (!InputText(p_Label, l_TextBuffer, l_BufferLength, p_Flags,
                     p_Scale)) {
        return false;
      }

      p_Name = l_TextBuffer[0] == '\0' ? LOW_NAME("")
                                       : LOW_NAME(l_TextBuffer);
      return true;
    }

  } // namespace Gui
} // namespace Low
