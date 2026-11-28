#include "LowEditorGui.h"

#include "LowEditor.h"
#include "LowEditorAssets.h"
#include "LowEditorMetadata.h"
#include "LowMath.h"
#include "LowUtilHandle.h"

#include "LowCoreEntity.h"

#include "LowMathVectorUtil.h"

#include "LowUtilString.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "IconsFontAwesome5.h"
#include "IconsLucide.h"
#include <string.h>

#include "LowGui.h"
#include "LowGuiIcons.h"
#include "LowGuiFonts.h"
#include "LowGuiThemes.h"
#include "LowGuiButtons.h"

#include "LowRenderer.h"
#include "LowRendererResourceManager.h"

#include <algorithm>
#include <limits>

namespace Low {
  namespace Editor {

    void drag_handle(Util::Handle p_Handle)
    {
      if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
        uint64_t l_Id = p_Handle.get_id();
        ImGui::SetDragDropPayload("DG_HANDLE", &l_Id, sizeof(l_Id));
        Util::Name l_Name;
        Util::RTTI::TypeInfo &l_TypeInfo =
            Util::Handle::get_type_info(p_Handle.get_type());

        if (l_TypeInfo.component) {
          Core::Entity l_Entity;
          l_TypeInfo.properties[N(entity)].get(p_Handle, &l_Entity);
          l_Name = l_Entity.get_name();
        } else {
          l_TypeInfo.properties[N(name)].get(p_Handle, &l_Name);
        }

        ImGui::Text(l_Name.c_str());

        ImGui::EndDragDropSource();
      }
    }

    namespace TB {

      static void PushToolbarStyle()
      {
        ImGuiStyle &style = ImGui::GetStyle();

        style.FrameRounding = 6.0f;
        style.PopupRounding = 6.0f;
        style.GrabRounding = 6.0f;
        style.WindowRounding = 0.0f;
        style.FrameBorderSize = 0.0f;
        style.ItemSpacing = ImVec2(6.0f, 6.0f);
        style.FramePadding = ImVec2(10.0f, 8.0f);

        ImGui::PushStyleColor(ImGuiCol_MenuBarBg,
                              ImVec4(0.10f, 0.11f, 0.13f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Button,
                              ImVec4(0.18f, 0.20f, 0.24f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                              ImVec4(0.24f, 0.27f, 0.32f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                              ImVec4(0.14f, 0.45f, 0.78f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Separator,
                              ImVec4(0.24f, 0.26f, 0.30f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Text,
                              ImVec4(0.90f, 0.92f, 0.95f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_TextDisabled,
                              ImVec4(0.55f, 0.58f, 0.62f, 1.00f));
      }

      static void PopToolbarStyle()
      {
        ImGui::PopStyleColor(7);
      }

      static bool ToolbarButton(const char *label,
                                bool active = false,
                                const ImVec2 &size = ImVec2(0, 0))
      {
        if (active) {
          ImGui::PushStyleColor(ImGuiCol_Button,
                                ImVec4(0.16f, 0.42f, 0.72f, 1.00f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                ImVec4(0.20f, 0.49f, 0.82f, 1.00f));
          ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                ImVec4(0.12f, 0.35f, 0.62f, 1.00f));
        }

        bool pressed = ImGui::Button(label, size);

        if (active)
          ImGui::PopStyleColor(3);

        return pressed;
      }

      static void SectionSeparator(float padX = 8.0f)
      {
        Gui::VerticalSeparator(padX);
      }

      static void DrawStatusPill(const char *text, ImVec4 color)
      {
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, color);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 999.0f);

        ImGui::Button(text);

        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
      }
    } // namespace TB
    void Toolbar(ToolbarState &state)
    {
      TB::PushToolbarStyle();

      if (ImGui::BeginMainMenuBar()) {
        const float toolbarHeight = ImGui::GetFrameHeight();

        // Left: blueprint name / editor context
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Blueprint");
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Text,
                              ImVec4(0.98f, 0.98f, 0.99f, 1.0f));
        ImGui::TextUnformatted(state.BlueprintName.c_str());
        ImGui::PopStyleColor();

        if (state.HasUnsavedChanges) {
          ImGui::SameLine();
          ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.20f, 1.0f),
                             "• Modified");
        }

        ImGui::SameLine();
        TB::SectionSeparator();

        // File-ish actions
        if (TB::ToolbarButton("Save")) {
          state.HasUnsavedChanges = false;
          // Save blueprint...
        }
        ImGui::SameLine();

        if (TB::ToolbarButton("Find")) {
          // Open find dialog...
        }
        ImGui::SameLine();

        if (TB::ToolbarButton("Class Settings")) {
          // Open class settings...
        }

        ImGui::SameLine();
        TB::SectionSeparator();

        // Build / run actions
        if (TB::ToolbarButton("Compile", !state.CompileSuccess)) {
          // Compile blueprint...
          state.CompileSuccess = true;
          state.HasUnsavedChanges = false;
        }
        ImGui::SameLine();

        if (TB::ToolbarButton(state.Simulating ? "Stop" : "Play",
                              state.Simulating)) {
          state.Simulating = !state.Simulating;
        }
        ImGui::SameLine();

        if (TB::ToolbarButton("Debug")) {
          // Open debug options...
        }

        ImGui::SameLine();
        TB::SectionSeparator();

        // Editing tools
        if (TB::ToolbarButton("Add")) {
          // Add node / menu...
        }
        ImGui::SameLine();

        if (TB::ToolbarButton("Blueprint Props")) {
          // Open blueprint properties...
        }

        // Right-aligned area
        float rightBlockWidth = 330.0f;
        float avail = ImGui::GetContentRegionAvail().x;
        if (avail > rightBlockWidth) {
          ImGui::SameLine(ImGui::GetCursorPosX() + avail -
                          rightBlockWidth);
        } else {
          ImGui::SameLine();
        }

        // Compile status
        if (state.CompileSuccess)
          TB::DrawStatusPill("Compiled",
                             ImVec4(0.16f, 0.50f, 0.24f, 1.0f));
        else
          TB::DrawStatusPill("Compile Error",
                             ImVec4(0.70f, 0.20f, 0.20f, 1.0f));

        ImGui::SameLine();

        // Zoom display
        ImGui::PushItemWidth(120.0f);
        ImGui::SliderFloat("##Zoom", &state.ZoomAmount, 0.25f, 2.00f,
                           "Zoom %.2fx");
        ImGui::PopItemWidth();

        ImGui::SameLine();

        if (TB::ToolbarButton("⋮", false,
                              ImVec2(toolbarHeight, 0.0f))) {
          ImGui::OpenPopup("ToolbarOverflow");
        }

        if (ImGui::BeginPopup("ToolbarOverflow")) {
          ImGui::MenuItem("Refresh Nodes");
          ImGui::MenuItem("Validate Blueprint");
          ImGui::MenuItem("Show References");
          ImGui::Separator();
          ImGui::MenuItem("Developer Tools");
          ImGui::EndPopup();
        }

        ImGui::EndMainMenuBar();
      }

      TB::PopToolbarStyle();
    }

    static Util::String g_RenamingId = "";
    static Util::Handle g_RenamingHandle = Util::Handle::DEAD;
    static Util::RTTI::TypeInfo g_RenameType;
    static bool g_RenameActive = false;
    static bool g_RenamePending = false;

    void Rename(const char *p_Id, Util::Handle p_Handle)
    {
      if (g_RenameActive) {
        return;
      }

      if (!p_Handle.is_registered_type()) {
        return;
      }
      g_RenameType = Util::Handle::get_type_info(p_Handle.get_type());

      g_RenamingHandle = p_Handle;
      g_RenamingId = p_Id;
      g_RenameActive = true;
      g_RenamePending = true;
    }

    bool RenamePopup(const char *p_Id)
    {
      static char l_NameBuffer[255];

      if (g_RenamePending && g_RenamingId == p_Id) {
        Util::Name l_CurrentName;
        g_RenameType.properties["name"].get(g_RenamingHandle,
                                            &l_CurrentName);
        strncpy(l_NameBuffer, l_CurrentName.c_str(), 255);
        l_NameBuffer[254] = '\0';

        ImGui::OpenPopup(p_Id);
        g_RenamePending = false;
      }

      bool l_Accepted = false;
      if (ImGui::BeginPopupModal(p_Id)) {
        if (!g_RenameActive) {
          ImGui::EndPopup();
          return false;
        }
        Gui::InputText("##name", l_NameBuffer, 255);
        ImGui::Dummy({0.0f, 3.0f});

        ImGui::Separator();
        if (Gui::Button("Cancel")) {
          g_RenameActive = false;
          g_RenamingHandle = Util::Handle::DEAD;
          ImGui::CloseCurrentPopup();
          ImGui::EndPopup();
          return false;
        }

        bool l_IsEnter = ImGui::IsKeyPressed(ImGuiKey_Enter);

        ImGui::SameLine();

        if (Gui::EditButton("Rename") || l_IsEnter) {
          Util::Name l_Name = LOW_NAME(l_NameBuffer);

          bool l_Ok = true;

          if (l_Ok) {
            g_RenameType.properties["name"].set(g_RenamingHandle,
                                                &l_Name);
            l_Accepted = true;
          }
          g_RenameActive = false;
          ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
      }

      return l_Accepted;
    }

    const ImVec2 g_AssetCardSize(140, 180);

    static AssetCardResult
    draw_asset_card(const AssetTypeMetadata &p_AssetType,
                    Renderer::EditorImage p_Image, const char *p_Name)
    {
      AssetCardResult result{};

      const float l_Rounding = 6.0f;

      const ImVec2 l_Padding(8.0f, 8.0f);

      ImGuiStyle &style = ImGui::GetStyle();

      // Sizes
      float thumb_h = g_AssetCardSize.y * 0.65f;
      float text_h = g_AssetCardSize.y - thumb_h;

      ImVec2 pos = ImGui::GetCursorScreenPos();
      ImVec2 card_max = pos + g_AssetCardSize;

      // Whole card is one button region
      ImGui::InvisibleButton("asset_card_btn", g_AssetCardSize);
      result.hovered = ImGui::IsItemHovered();
      result.clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
      result.doubleClicked =
          ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
          result.hovered;
      result.rightClicked =
          ImGui::IsItemClicked(ImGuiMouseButton_Right);

      ImDrawList *dl = ImGui::GetWindowDrawList();

      {
        // Parameters (tweak as you like)
        const float stripe_h = 8.0f; // thickness of the stripe
        const ImU32 stripe_col =
            Gui::color_to_imcolor(p_AssetType.get_color());

        // Stripe rect (bottom of the card)
        ImVec2 stripe_min(pos.x, card_max.y - stripe_h);
        ImVec2 stripe_max(card_max.x, card_max.y);

        // Draw AFTER card background, BEFORE the border so the
        // border outlines it
        dl->AddRectFilled(stripe_min, stripe_max, stripe_col,
                          l_Rounding, ImDrawFlags_RoundCornersBottom);
      }

      // Background
      ImU32 col_bg = result.hovered
                         ? ImGui::GetColorU32(ImGuiCol_HeaderHovered)
                         : ImGui::GetColorU32(ImGuiCol_FrameBg);
      dl->AddRectFilled(pos, card_max - ImVec2(0.0f, 3.0f), col_bg,
                        l_Rounding);
      dl->AddRect(pos, card_max, ImGui::GetColorU32(ImGuiCol_Border),
                  l_Rounding);

      // Thumbnail
      ImVec2 thumb_min = pos;
      ImVec2 thumb_max =
          ImVec2(pos.x + g_AssetCardSize.x, pos.y + thumb_h);
      ImVec2 img_max = ImVec2(pos.x + thumb_h, pos.y + thumb_h);

      Renderer::EditorImage l_EditorImage = p_Image;

      const float l_FallbackSize = thumb_h * 0.7f;

      if (l_EditorImage.is_alive() &&
          l_EditorImage.get_state() ==
              Renderer::TextureState::UNLOADED) {
        Renderer::ResourceManager::load_editor_image(l_EditorImage);
      }

      const bool l_IsFallbackEditorImage = false;

      const ImVec2 l_FallbackMin =
          pos +
          ImVec2(
              ((thumb_max.x - thumb_min.x) - l_FallbackSize) / 2.0f,
              ((thumb_max.y - thumb_min.y) - l_FallbackSize) / 2.0f);

      if (l_EditorImage.is_alive() &&
          l_EditorImage.get_state() ==
              Renderer::TextureState::LOADED) {

        if (l_IsFallbackEditorImage) {
          dl->AddRectFilled(thumb_min, thumb_max,
                            Gui::make_imcolor(0.66f, 0.66, 0.66),
                            // ImGui::GetColorU32(ImGuiCol_WindowBg),
                            l_Rounding, ImDrawFlags_RoundCornersTop);

          dl->AddImage(l_EditorImage.get_gpu().get_imgui_texture_id(),
                       l_FallbackMin,
                       l_FallbackMin +
                           ImVec2(l_FallbackSize, l_FallbackSize));
        } else {
          dl->AddImageRounded(
              l_EditorImage.get_gpu().get_imgui_texture_id(),
              thumb_min, thumb_max, ImVec2(0, 0), ImVec2(1, 1),
              IM_COL32_WHITE, l_Rounding,
              ImDrawFlags_RoundCornersTop);
        }
      }

      // Filename
      float text_y = thumb_max.y + l_Padding.y;
      {
        ImVec2 name_pos =
            ImVec2(pos.x + l_Padding.x, thumb_max.y + l_Padding.y);

        // Available width for text inside the card
        float name_w = g_AssetCardSize.x - l_Padding.x * 2.0f;

        // Clipping rect (only text inside this box will be visible)
        ImVec2 clip_min = name_pos;
        ImVec2 clip_max =
            ImVec2(pos.x + g_AssetCardSize.x - l_Padding.x,
                   name_pos.y + ImGui::GetTextLineHeight());

        // Draw with ellipsis
        ImGui::RenderTextEllipsis(
            dl,                // draw list
            name_pos,          // top-left pos
            clip_max,          // max pos (text won't go beyond)
            clip_max.x,        // ellipsis max x
            p_Name, nullptr,   // text
            nullptr            // wrap width
        );
      }

      {
        const Util::String type_str = Util::StringHelper::to_upper(
            p_AssetType.get_display_name());
        ImVec2 type_size = ImGui::CalcTextSize(type_str.c_str());
        ImVec2 type_pos(pos.x + l_Padding.x,
                        card_max.y - style.FramePadding.y -
                            type_size.y - 6.0f);
        ImVec4 l_Color = ImGui::GetStyleColorVec4(ImGuiCol_Text);
        l_Color.w = 0.3f;
        ImGui::PushFont(
            Gui::Fonts::UI(14, Gui::Fonts::Weight::Light));
        dl->AddText(type_pos, ImColor(l_Color), type_str.c_str());
        ImGui::PopFont();
      }

      return result;
    }

    AssetCardResult asset_card(const AssetFileId p_Id)
    {
      AssetFile l_AssetFile;
      if (!find_asset_file(p_Id, l_AssetFile)) {
        AssetCardResult l_Result;
        return l_Result;
      }
      return asset_card(l_AssetFile);
    }

    AssetCardResult asset_card(const AssetFile &p_AssetFile)
    {
      const AssetTypeMetadata *l_AssetType =
          find_asset_type(p_AssetFile.asset_type_identifier);
      if (!l_AssetType) {
        return {};
      }

      ImGui::PushID(p_AssetFile.id);
      const AssetCardResult l_Result = draw_asset_card(
          *l_AssetType,
          l_AssetType->get_editor_image_for_asset_file(
              p_AssetFile.id),
          p_AssetFile.display_name.c_str());
      ImGui::PopID();

      return l_Result;
    }

    AssetCardResult asset_row(const AssetTypeMetadata &p_AssetType,
                              Util::Handle p_Handle,
                              const char *p_Name)
    {
      AssetCardResult l_Result{};

      const float l_Height = 32.0f;
      const float l_Rounding = 6.0f;
      const float l_Padding = 10.0f;
      const float l_SwatchSize = 10.0f;

      ImGui::PushID((int)p_Handle.get_index());

      const ImVec2 l_Size(
          LOW_MATH_MAX(ImGui::GetContentRegionAvail().x, 1.0f),
          l_Height);
      const ImVec2 l_Min = ImGui::GetCursorScreenPos();
      const ImVec2 l_Max = l_Min + l_Size;

      ImGui::InvisibleButton("asset_row_btn", l_Size);
      l_Result.hovered = ImGui::IsItemHovered();
      l_Result.clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
      l_Result.doubleClicked =
          l_Result.hovered &&
          ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
      l_Result.rightClicked =
          ImGui::IsItemClicked(ImGuiMouseButton_Right);

      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();

      l_DrawList->AddRectFilled(
          l_Min, l_Max,
          ImGui::GetColorU32(l_Result.hovered ? ImGuiCol_HeaderHovered
                                              : ImGuiCol_FrameBg),
          l_Rounding);
      l_DrawList->AddRect(l_Min, l_Max,
                          ImGui::GetColorU32(ImGuiCol_Border),
                          l_Rounding);

      const ImVec2 l_SwatchMin(
          l_Min.x + l_Padding,
          l_Min.y + (l_Height - l_SwatchSize) * 0.5f);
      l_DrawList->AddRectFilled(
          l_SwatchMin,
          l_SwatchMin + ImVec2(l_SwatchSize, l_SwatchSize),
          Gui::color_to_imcolor(p_AssetType.get_color()), 2.0f);

      const ImVec2 l_TextMin(
          l_SwatchMin.x + l_SwatchSize + l_Padding,
          l_Min.y + (l_Height - ImGui::GetTextLineHeight()) * 0.5f);
      const ImVec2 l_TextMax(l_Max.x - l_Padding,
                             l_TextMin.y +
                                 ImGui::GetTextLineHeight());
      ImGui::RenderTextEllipsis(l_DrawList, l_TextMin, l_TextMax,
                                l_TextMax.x, p_Name, nullptr,
                                nullptr);

      ImGui::PopID();

      return l_Result;
    }

    AssetCardResult
    asset_element(const AssetTypeMetadata &p_AssetType,
                  Util::Handle p_Handle, const char *p_Name)
    {
      if (!p_AssetType.provides_editor_image()) {
        return asset_row(p_AssetType, p_Handle, p_Name);
      }

      ImGui::PushID((int)p_Handle.get_index());
      const AssetCardResult l_Result = draw_asset_card(
          p_AssetType,
          p_AssetType.get_editor_image_for_handle(p_Handle), p_Name);
      ImGui::PopID();

      return l_Result;
    }

    AssetCardResult folder_card(const AssetDirectoryId p_Id)
    {
      AssetDirectory l_Directory;
      if (!find_asset_directory(p_Id, l_Directory)) {
        return {};
      }
      return folder_card(l_Directory);
    }

    AssetCardResult folder_card(const AssetDirectory &p_Directory)
    {
      AssetCardResult l_Result{};
      ImGui::PushID(p_Directory.id);

      const ImVec2 l_Pos = ImGui::GetCursorScreenPos();
      ImGui::InvisibleButton("folder_card_btn", g_AssetCardSize);
      l_Result.hovered = ImGui::IsItemHovered();
      l_Result.clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
      l_Result.doubleClicked =
          l_Result.hovered &&
          ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
      l_Result.rightClicked =
          ImGui::IsItemClicked(ImGuiMouseButton_Right);

      const Gui::Theme &l_Theme = Gui::theme_get_current();
      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();

      ImFont *l_IconFont = Gui::Fonts::UI(40);
      const float l_IconSize = 80.0f;
      const ImVec2 l_IconExtent = l_IconFont->CalcTextSizeA(
          l_IconSize, std::numeric_limits<float>::max(), 0.0f,
          ICON_CI_FOLDER);
      const ImVec2 l_IconPos(
          l_Pos.x + (g_AssetCardSize.x - l_IconExtent.x) * 0.5f,
          l_Pos.y + (172.0f - l_IconExtent.y) * 0.5f);
      l_DrawList->AddText(
          l_IconFont, l_IconSize, l_IconPos,
          Gui::color_to_imcolor(
              l_Result.hovered ? l_Theme.text : l_Theme.textDisabled),
          ICON_CI_FOLDER);

      const float l_PillHeight = 30.0f;
      const ImVec2 l_PillMin(l_Pos.x + 8.0f,
                             l_Pos.y + g_AssetCardSize.y - 24.0f -
                                 l_PillHeight);
      const ImVec2 l_PillMax(l_Pos.x + g_AssetCardSize.x - 8.0f,
                             l_PillMin.y + l_PillHeight);
      const ImU32 l_PillColor = Gui::color_to_imcolor(
          l_Result.hovered ? l_Theme.headerHover : l_Theme.input);
      l_DrawList->AddRectFilled(l_PillMin, l_PillMax, l_PillColor,
                                6.0f);

      ImGui::PushFont(Gui::Fonts::UI(17));
      const char *l_Name = p_Directory.display_name.c_str();
      const ImVec2 l_NameSize = ImGui::CalcTextSize(l_Name);
      const ImVec2 l_TextMin(
          l_PillMin.x + 8.0f,
          l_PillMin.y +
              (l_PillHeight - ImGui::GetTextLineHeight()) * 0.5f);
      const ImVec2 l_TextMax(l_PillMax.x - 8.0f,
                             l_TextMin.y +
                                 ImGui::GetTextLineHeight());
      const float l_TextWidth = l_TextMax.x - l_TextMin.x;
      const ImVec2 l_TextPos(
          l_TextMin.x + (l_NameSize.x < l_TextWidth
                             ? (l_TextWidth - l_NameSize.x) * 0.5f
                             : 0.0f),
          l_TextMin.y);
      ImGui::PushStyleColor(ImGuiCol_Text,
                            Gui::color_to_imvec4(l_Theme.text));
      ImGui::RenderTextEllipsis(l_DrawList, l_TextPos, l_TextMax,
                                l_TextMax.x, l_Name, nullptr,
                                nullptr);
      ImGui::PopStyleColor();
      ImGui::PopFont();

      ImGui::PopID();
      return l_Result;
    }

    CollectionListResult
    collection_list(Util::Function<void()> p_Content,
                    const bool p_AllowAdd,
                    const Util::String &p_AddTest,
                    const bool p_DisplayCount, const int p_Count)
    {

      ImGui::BeginGroup();

      CollectionListResult l_Result;

      if (p_AllowAdd) {
        if (Gui::AddButton(p_AddTest.c_str())) {
          l_Result.added = true;
        }
      }

      if (p_DisplayCount) {
        if (p_AllowAdd) {

          const float l_ButtonH =
              ImGui::GetItemRectSize().y; // right after AddButton
          ImGui::SameLine();
          ImGui::SetCursorPosY(
              ImGui::GetCursorPosY() +
              (l_ButtonH - ImGui::GetTextLineHeight()) * 0.5f);
        }

        Util::StringBuilder l_CountText;
        l_CountText.append(p_Count).append(" entries");

        ImGui::Text(l_CountText.get().c_str());
      }

      ImGui::Dummy(ImVec2(0, 10.0f));

      ImGui::PushStyleColor(ImGuiCol_ChildBg,
                            ImVec4(0.12f, 0.12f, 0.14f, 1.0f));

      ImGui::BeginChild("collection_content", ImVec2(0.0f, 120.0f),
                        ImGuiChildFlags_None);

      p_Content();

      ImGui::EndChild();

      ImGui::PopStyleColor();

      ImGui::EndGroup();

      return l_Result;
    }

  } // namespace Editor
} // namespace Low
