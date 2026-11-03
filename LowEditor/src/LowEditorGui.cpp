#include "LowEditorGui.h"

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

    AssetCardResult
    asset_card(const Util::FileSystem::FileWatcher &p_FileWatcher)
    {
      return asset_card(
          p_FileWatcher.watchHandle,
          static_cast<AssetType>(p_FileWatcher.typeEnum),
          p_FileWatcher.handle, p_FileWatcher.nameCleanPrettified);
    }

    const ImVec2 g_AssetCardSize(140, 180);

    AssetCardResult asset_card(const u64 p_Id,
                               const AssetType p_AssetType,
                               const Util::Handle p_Handle,
                               const Util::String &p_DisplayName)
    {

      ImGui::PushID(p_Id);

      const float l_Rounding = 6.0f;

      const ImVec2 l_Padding(8.0f, 8.0f);

      AssetCardResult result{};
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
        const ImU32 stripe_col = Gui::color_to_imcolor(
            get_color_for_asset_type(p_AssetType));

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

      Renderer::EditorImage l_EditorImage = Util::Handle::DEAD;

      const float l_FallbackSize = thumb_h * 0.7f;

      switch (p_AssetType) {
      case AssetType::Mesh: {
        Renderer::Mesh l_Mesh = p_Handle.get_id();

        if (l_Mesh.is_alive()) {
          l_EditorImage = l_Mesh.get_editor_image();
        }
        break;
      }
      case AssetType::Texture: {
        Renderer::Texture l_Texture = p_Handle.get_id();

        if (l_Texture.is_alive()) {
          l_EditorImage = l_Texture.get_editor_image();
        }
        break;
      }
      }

      if (l_EditorImage.is_alive() &&
          l_EditorImage.get_state() ==
              Renderer::TextureState::UNLOADED) {
        Renderer::ResourceManager::load_editor_image(l_EditorImage);
      }

      const bool l_IsFallbackEditorImage =
          (!l_EditorImage.is_alive() ||
           l_EditorImage.get_state() !=
               Renderer::TextureState::LOADED);
      if (l_IsFallbackEditorImage) {
        l_EditorImage = get_editor_image_for_asset_type(p_AssetType);
      }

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
        const char *name_str = p_DisplayName.c_str();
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
            name_str, nullptr, // text
            nullptr            // wrap width
        );
      }

      {
        const char *type_str = Util::StringHelper::to_upper(
                                   get_asset_type_name(p_AssetType))
                                   .c_str();
        ImVec2 type_size = ImGui::CalcTextSize(type_str);
        ImVec2 type_pos(pos.x + l_Padding.x,
                        card_max.y - style.FramePadding.y -
                            type_size.y - 6.0f);
        ImVec4 l_Color = ImGui::GetStyleColorVec4(ImGuiCol_Text);
        l_Color.w = 0.3f;
        ImGui::PushFont(
            Gui::Fonts::UI(14, Gui::Fonts::Weight::Light));
        dl->AddText(type_pos, ImColor(l_Color), type_str);
        ImGui::PopFont();
      }

      ImGui::PopID();

      return result;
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
