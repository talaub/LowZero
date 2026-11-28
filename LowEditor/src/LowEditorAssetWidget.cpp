#include "LowEditorAssetWidget.h"

#include "LowEditorAssets.h"
#include "LowEditorMetadata.h"
#include "LowGui.h"
#include "LowGuiThemes.h"
#include "LowGuiFonts.h"
#include "LowGuiButtons.h"

#include "LowCoreUiWidgetAsset.h"
#include "LowEditorGui.h"
#include "LowEditorMainWindow.h"
#include "LowEditorTypeEditor.h"
#include "LowMath.h"
#include "LowRendererMaterial.h"
#include "LowRendererMaterialResource.h"
#include "LowRendererMeshResource.h"
#include "LowRendererSkeletonResource.h"
#include "LowRendererTextureState.h"
#include "LowRendererMesh.h"
#include "LowRendererResourceManager.h"
#include "LowRendererEditorImage.h"
#include "LowUtilAssert.h"
#include "LowUtilFileSystem.h"
#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "IconsLucide.h"
#include "LowUtilAssetManager.h"

#include "LowEditor.h"
#include "LowCorePrefab.h"

#include "LowUtil.h"
#include "LowUtilString.h"

#define UPDATE_INTERVAL 3.0f

namespace Low {
  namespace Editor {

    const ImVec2 g_Margin(14.0f, 8.0f);

    static bool render_asset_creation_menu_entry(
        AssetCreation::Action &p_Action,
        const AssetCreation::Context &p_Context)
    {
      bool l_Enabled = true;
      if (p_Action.is_enabled) {
        l_Enabled = p_Action.is_enabled(p_Context);
      }

      const ImVec2 l_Start = ImGui::GetCursorScreenPos();
      const float l_Width = ImGui::GetContentRegionAvail().x;
      const float l_Height = 54.0f;
      const float l_PreviewSize = 44.0f;
      const float l_Rounding = 5.0f;

      ImGui::PushID((int)p_Action.id.m_Index);
      const bool l_Clicked =
          ImGui::InvisibleButton("creation_entry",
                                 ImVec2(l_Width, l_Height)) &&
          l_Enabled;
      const bool l_Hovered = ImGui::IsItemHovered() && l_Enabled;
      ImGui::PopID();

      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
      const Gui::Theme &l_Theme = Gui::theme_get_current();
      const ImVec2 l_End(l_Start.x + l_Width, l_Start.y + l_Height);

      const ImU32 l_Background =
          l_Hovered ? Gui::color_to_imcolor(l_Theme.headerHover)
                    : Gui::color_to_imcolor(l_Theme.input);
      const ImU32 l_TextColor = ImGui::GetColorU32(
          l_Enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled);

      l_DrawList->AddRectFilled(l_Start, l_End, l_Background,
                                l_Rounding);
      l_DrawList->AddRect(l_Start, l_End,
                          Gui::color_to_imcolor(l_Theme.border),
                          l_Rounding);
      l_DrawList->AddRectFilled(
          l_Start, ImVec2(l_Start.x + 3.0f, l_End.y),
          Gui::color_to_imcolor(
              get_color_for_asset_type(p_Action.assetTypeIdentifier)),
          l_Rounding, ImDrawFlags_RoundCornersLeft);

      const ImVec2 l_IconMin(l_Start.x + 10.0f, l_Start.y + 5.0f);
      const ImVec2 l_IconMax(l_IconMin.x + l_PreviewSize,
                             l_IconMin.y + l_PreviewSize);

      Renderer::EditorImage l_Image = get_editor_image_for_asset_type(
          p_Action.assetTypeIdentifier);
      if (l_Image.is_alive() &&
          l_Image.get_state() == Renderer::TextureState::LOADED &&
          l_Image.get_gpu().is_imgui_texture_initialized()) {
        l_DrawList->AddImage(l_Image.get_gpu().get_imgui_texture_id(),
                             l_IconMin, l_IconMax);
      } else {
        Util::String l_Fallback =
            p_Action.icon.empty() ? "+" : p_Action.icon;
        const ImVec2 l_TextSize =
            ImGui::CalcTextSize(l_Fallback.c_str());
        l_DrawList->AddText(
            ImVec2(l_IconMin.x +
                       ((l_PreviewSize - l_TextSize.x) * 0.5f),
                   l_IconMin.y +
                       ((l_PreviewSize - l_TextSize.y) * 0.5f)),
            l_TextColor, l_Fallback.c_str());
      }

      const float l_TextX = l_IconMax.x + 10.0f;
      const ImVec2 l_NamePos(l_TextX, l_Start.y + 8.0f);
      const ImVec2 l_NameClipMax(
          l_End.x - 10.0f, l_NamePos.y + ImGui::GetTextLineHeight());
      ImGui::RenderTextEllipsis(
          l_DrawList, l_NamePos, l_NameClipMax, l_NameClipMax.x,
          p_Action.label.c_str(), nullptr, nullptr);

      const Util::String l_TypeName = Util::StringHelper::to_upper(
          get_asset_type_name(p_Action.assetTypeIdentifier));
      ImVec4 l_TypeColor = ImGui::GetStyleColorVec4(ImGuiCol_Text);
      l_TypeColor.w = 0.3f;
      ImGui::PushFont(Gui::Fonts::UI(14, Gui::Fonts::Weight::Light));
      l_DrawList->AddText(ImVec2(l_TextX, l_Start.y + 31.0f),
                          ImColor(l_TypeColor), l_TypeName.c_str());
      ImGui::PopFont();

      if (!l_Enabled) {
        l_DrawList->AddRectFilled(
            l_Start, l_End,
            ImGui::GetColorU32(ImGuiCol_ModalWindowDimBg),
            l_Rounding);
      }

      return l_Clicked;
    }

    void AssetWidget::save_prefab_asset(Util::Handle p_Handle)
    {
      Core::Prefab l_Asset = p_Handle.get_id();

      /*
      Util::Yaml::Node l_Node;
      l_Asset.serialize(l_Node);
      Util::String l_Path =
          Util::get_project().dataPath + "/assets/prefabs/" +
          LOW_TO_STRING(l_Asset.get_unique_id()) + ".prefab.yaml";

      if (g_Paths.find(p_Handle) != g_Paths.end()) {
        l_Path = g_Paths[p_Handle];
      }

      Util::Yaml::write_file(l_Path.c_str(), l_Node);
      */

      LOW_LOG_INFO << "Saved prefab '" << l_Asset.get_name()
                   << "' to file." << LOW_LOG_END;
    }

    AssetWidget::AssetWidget()
        : m_ContextMenuHandle(Util::Handle::DEAD),
          m_PendingCreationAction(nullptr)
    {
    }

    void AssetWidget::render_directory_list(
        const AssetDirectoryId p_DirectoryId,
        const Util::String p_DisplayName, const bool p_DefaultOpen)
    {
      if (is_hidden_directory(p_DirectoryId)) {
        return;
      }
      ImGuiTreeNodeFlags l_BaseFlags =
          ImGuiTreeNodeFlags_OpenOnArrow |
          ImGuiTreeNodeFlags_OpenOnDoubleClick |
          ImGuiTreeNodeFlags_SpanAvailWidth;

      AssetDirectory l_Directory;
      if (!find_asset_directory(p_DirectoryId, l_Directory)) {
        return;
      }

      const bool l_Leaf = l_Directory.directories.empty();

      if (l_Leaf) {
        l_BaseFlags |= ImGuiTreeNodeFlags_Leaf |
                       ImGuiTreeNodeFlags_NoTreePushOnOpen;
      }

      if (p_DefaultOpen) {
        l_BaseFlags |= ImGuiTreeNodeFlags_DefaultOpen;
      }

      Util::String l_DisplayName = l_Directory.display_name;
      if (!p_DisplayName.empty()) {
        l_DisplayName = p_DisplayName;
      }

      if (m_SelectedDirectory == p_DirectoryId) {
        l_BaseFlags |= ImGuiTreeNodeFlags_Selected;
      }

      ImGui::PushID(p_DirectoryId);

      const bool l_Open = ImGui::TreeNodeEx(
          "##row", l_BaseFlags, "%s", l_DisplayName.c_str());

      if (ImGui::IsItemClicked()) {
        m_SelectedDirectory = p_DirectoryId;
      }

      if (!l_Leaf && l_Open) {
        for (const AssetDirectoryId i_DirectoryId :
             l_Directory.directories) {

          render_directory_list(i_DirectoryId);
        }
        ImGui::TreePop();
      }

      ImGui::PopID();
    }

    void AssetWidget::render_directory_content(
        const AssetDirectoryId p_AssetDirectoryId)
    {
      float l_AvailableWidth = ImGui::GetContentRegionAvail().x;
      if (l_AvailableWidth <= 0.0f) {
        return;
      }

      AssetDirectory l_Directory;
      if (!find_asset_directory(p_AssetDirectoryId, l_Directory)) {
        LOW_UNEXPECTED();
        return;
      }

      float l_TotalWidth = g_AssetCardSize.x + g_Margin.x;
      const int l_Cols = LOW_MATH_MAX(
          1, (int)Math::Util::floor((l_AvailableWidth + g_Margin.x) /
                                    l_TotalWidth));

      int l_Column = 0;

      if (m_ShowDirectories) {
        for (const AssetDirectoryId i_DirectoryId :
             l_Directory.directories) {
          if (is_hidden_directory(i_DirectoryId)) {
            continue;
          }
          AssetCardResult i_Result = folder_card(i_DirectoryId);

          if (i_Result.doubleClicked) {
            m_SelectedDirectory = i_DirectoryId;
          }

          l_Column++;
          if (l_Column < l_Cols) {
            ImGui::SameLine(0.0f, g_Margin.x);
          } else {
            l_Column = 0;
            ImGui::Dummy(ImVec2(0, g_Margin.y)); // vertical margin
          }
        }
      }

      for (const AssetFileId i_FileId : l_Directory.files) {
        AssetFile i_File;
        if (!find_asset_file(i_FileId, i_File)) {
          LOW_UNEXPECTED();
          continue;
        }

        const AssetTypeMetadata *i_AssetType =
            find_asset_type(i_File.asset_type_identifier);

        const AssetCardResult i_Result = asset_card(i_File);

        if (i_Result.clicked) {
        }
        if (i_Result.doubleClicked) {
          i_AssetType->open_asset_file(i_FileId);
        }
        if (i_Result.rightClicked) {
          Util::AssetManager::Bundle i_Bundle;
          if (Util::AssetManager::find_bundle_by_id(i_File.bundle_id,
                                                    i_Bundle)) {
            m_ContextMenuHandle = i_Bundle.handle;
            ImGui::OpenPopup("AssetTypeActionContextMenu");
          }
        }

        l_Column++;
        if (l_Column < l_Cols) {
          ImGui::SameLine(0.0f, g_Margin.x);
        } else {
          l_Column = 0;
          ImGui::Dummy(ImVec2(0, g_Margin.y)); // vertical margin
        }
      }

      TypeEditor::render_context_menu(
          "AssetTypeActionContextMenu", m_ContextMenuHandle,
          TypeActionSurface::AssetWidgetContextMenu);
    }

    void AssetWidget::render(float p_Delta)
    {
      ImGui::Begin(ICON_LC_FILE " Assets");
      if (!m_Initialized) {
        if (is_asset_database_initialized()) {
          m_Initialized = true;
          m_SelectedDirectory = get_asset_data_directory_id();
        }

        ImGui::End();
        return;
      }

      ImGui::PushStyleColor(
          ImGuiCol_ChildBg,
          ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
      ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                          ImVec2(8.0f, 10.0f));
      ImGui::BeginChild(
          "Categories", ImVec2(200, ImGui::GetContentRegionAvail().y),
          false, ImGuiWindowFlags_AlwaysUseWindowPadding);
      ImGui::PopStyleVar(2);
      ImGui::PopStyleColor();

      {
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
                            ImVec2(8.0f, 5.0f));
        render_directory_list(get_asset_data_directory_id(), "Game",
                              true);
        ImGui::PopStyleVar(2);
      }

      ImGui::EndChild();

      ImGui::SameLine();

      ImGui::BeginGroup();

      const float l_ToolbarHeight = 40.0f;

      {
        struct BreadcrumbEntry
        {
          Util::String label;
          AssetDirectoryId directory_id;
        };
        Util::List<BreadcrumbEntry> l_Breadcrumbs;
        const AssetDirectoryId l_DataDirectoryId =
            get_asset_data_directory_id();
        {
          AssetDirectoryId l_BcId = m_SelectedDirectory;
          AssetDirectory i_Directory;

          while (l_BcId != l_DataDirectoryId) {
            if (!find_asset_directory(l_BcId, i_Directory)) {
              break;
            }

            l_Breadcrumbs.emplace_back(i_Directory.display_name,
                                       l_BcId);
            l_BcId = i_Directory.directory_id;
          }
        }

        l_Breadcrumbs.emplace_back("Game", l_DataDirectoryId);

        const Gui::Theme &l_Theme = Gui::theme_get_current();

        const float l_PadX = 10.0f;
        const float l_CrumbHeight = 26.0f;
        const float l_CrumbPadX = 8.0f;
        const float l_ChevronWidth = 18.0f;

        ImGui::PushStyleColor(
            ImGuiCol_ChildBg,
            ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::BeginChild(
            "Toolbar",
            ImVec2(ImGui::GetContentRegionAvail().x, l_ToolbarHeight),
            false,
            ImGuiWindowFlags_NoScrollbar |
                ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
        const ImVec2 l_Origin = ImGui::GetWindowPos();
        const float l_Width = ImGui::GetWindowSize().x;
        const float l_CrumbY =
            l_Origin.y + (l_ToolbarHeight - l_CrumbHeight) * 0.5f;

        // Filter button, right aligned and vertically centered
        {
          // Mirrors the size computation in Gui::Button
          const ImVec2 l_FilterLabelSize =
              ImGui::CalcTextSize("Filter");
          const float l_FilterWidth =
              15.0f + l_FilterLabelSize.x + 7.0f + 20.0f;
          const float l_FilterHeight =
              LOW_MATH_MAX(15.0f, l_FilterLabelSize.y) + 10.0f;

          ImGui::SetCursorPos(
              ImVec2(l_Width - l_FilterWidth - l_PadX,
                     (l_ToolbarHeight - l_FilterHeight) * 0.5f));
          if (Gui::Button("Filter", false, ICON_LC_FILTER)) {
            ImGui::OpenPopup("Filterpopup");
          }
        }

        if (ImGui::BeginPopup("Filterpopup")) {
          Gui::Checkbox("Show directories", &m_ShowDirectories);
          ImGui::EndPopup();
        }

        // Breadcrumbs
        {
          float i_X = l_Origin.x + l_PadX;
          const float l_TextOffsetY =
              (l_CrumbHeight - ImGui::GetTextLineHeight()) * 0.5f;

          for (int i = l_Breadcrumbs.size() - 1; i >= 0; --i) {
            const bool i_Last = i == 0;
            const char *i_Label = l_Breadcrumbs[i].label.c_str();

            const ImVec2 i_TextSize = ImGui::CalcTextSize(i_Label);
            const ImVec2 i_Size(i_TextSize.x + l_CrumbPadX * 2.0f,
                                l_CrumbHeight);

            ImGui::SetCursorScreenPos(ImVec2(i_X, l_CrumbY));
            ImGui::PushID(i);
            ImGui::InvisibleButton("crumb", i_Size);
            ImGui::PopID();

            const bool i_Hovered = ImGui::IsItemHovered();
            const bool i_Held = ImGui::IsItemActive();
            if (ImGui::IsItemClicked()) {
              m_SelectedDirectory = l_Breadcrumbs[i].directory_id;
            }
            if (i_Hovered) {
              ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }

            if (i_Hovered || i_Held) {
              l_DrawList->AddRectFilled(
                  ImVec2(i_X, l_CrumbY),
                  ImVec2(i_X + i_Size.x, l_CrumbY + i_Size.y),
                  Gui::color_to_imcolor(i_Held ? l_Theme.buttonActive
                                               : l_Theme.buttonHover),
                  4.0f);
            }

            l_DrawList->AddText(
                ImVec2(i_X + l_CrumbPadX, l_CrumbY + l_TextOffsetY),
                Gui::color_to_imcolor((i_Last || i_Hovered)
                                          ? l_Theme.text
                                          : l_Theme.subtext),
                i_Label);

            i_X += i_Size.x;

            if (!i_Last) {
              const ImVec2 i_ChevronSize =
                  ImGui::CalcTextSize(ICON_LC_CHEVRON_RIGHT);
              l_DrawList->AddText(
                  ImVec2(
                      i_X + (l_ChevronWidth - i_ChevronSize.x) * 0.5f,
                      l_CrumbY +
                          (l_CrumbHeight - i_ChevronSize.y) * 0.5f),
                  Gui::color_to_imcolor(l_Theme.textDisabled),
                  ICON_LC_CHEVRON_RIGHT);
              i_X += l_ChevronWidth;
            }
          }
        }

        ImGui::EndChild();
      }

      {
        ImVec2 l_Cursor = ImGui::GetCursorScreenPos();
        ImRect l_Rect(
            l_Cursor,
            {l_Cursor.x + ImGui::GetContentRegionAvail().x,
             l_Cursor.y + ImGui::GetContentRegionAvail().y});
        ImGui::BeginChild("Content",
                          ImVec2(ImGui::GetContentRegionAvail().x,
                                 ImGui::GetContentRegionAvail().y));

        render_directory_content(m_SelectedDirectory);

        if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() &&
            ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
          ImGui::OpenPopup("WINDOWCONTEXT");
        }

        bool l_OpenNameDialog = false;
        bool l_OpenCustomDialog = false;

        ImGui::SetNextWindowSize(ImVec2(280.0f, 0.0f),
                                 ImGuiCond_Appearing);
        if (ImGui::BeginPopup("WINDOWCONTEXT")) {
          using namespace Low::Util::FileSystem;
          AssetDirectory l_Directory;
          if (find_asset_directory(m_SelectedDirectory,
                                   l_Directory)) {
            AssetCreation::Context l_Context;
            l_Context.directoryPath = l_Directory.path;

            Util::List<AssetCreation::Action *> l_Actions;
            AssetCreation::collect_actions(l_Context, l_Actions);

            if (l_Actions.empty()) {
              ImGui::MenuItem("No creation actions", nullptr, false,
                              false);
            }

            for (AssetCreation::Action *i_Action : l_Actions) {
              if (render_asset_creation_menu_entry(*i_Action,
                                                   l_Context)) {
                m_PendingCreationAction = i_Action;
                m_CreationDirectoryPath = l_Context.directoryPath;

                const char *l_DefaultName =
                    i_Action->defaultName.is_valid()
                        ? i_Action->defaultName.c_str()
                        : "Asset";
                m_CreationName = LOW_NAME(l_DefaultName);

                if (i_Action->render_dialog) {
                  l_OpenCustomDialog = true;
                } else {
                  l_OpenNameDialog = true;
                }
              }
              ImGui::Dummy(ImVec2(0.0f, 4.0f));
            }
            ImGui::EndPopup();
          }
        }

        if (l_OpenNameDialog) {
          ImGui::OpenPopup("Create Asset");
        }
        if (l_OpenCustomDialog) {
          ImGui::OpenPopup("AssetCreationCustomDialog");
        }

        if (m_PendingCreationAction) {
          ImGuiViewport *l_Viewport = ImGui::GetMainViewport();
          ImGui::SetNextWindowPos(l_Viewport->GetCenter(),
                                  ImGuiCond_Appearing,
                                  ImVec2(0.5f, 0.5f));
          ImGui::SetNextWindowSize(ImVec2(420.0f, 0.0f),
                                   ImGuiCond_Appearing);
        }

        if (m_PendingCreationAction &&
            ImGui::BeginPopupModal(
                "Create Asset", nullptr,
                ImGuiWindowFlags_AlwaysAutoResize |
                    ImGuiWindowFlags_NoSavedSettings)) {
          ImGui::TextUnformatted(
              m_PendingCreationAction->label.c_str());
          ImGui::Spacing();

          Gui::NameInput("Name", m_CreationName, 128);
          const bool l_SubmitName =
              ImGui::IsItemFocused() &&
              (ImGui::IsKeyPressed(ImGuiKey_Enter) ||
               ImGui::IsKeyPressed(ImGuiKey_KeypadEnter));

          ImGui::Spacing();

          const bool l_CanCreate = m_CreationName.is_valid() &&
                                   m_CreationName.c_str()[0] != '\0';
          if (ImGui::Button("Create") && l_CanCreate) {
            AssetCreation::Context l_Context;
            l_Context.directoryPath = m_CreationDirectoryPath;
            if (m_PendingCreationAction->create) {
              m_PendingCreationAction->create(l_Context,
                                              m_CreationName);
            }
            m_PendingCreationAction = nullptr;
            ImGui::CloseCurrentPopup();
          }
          if (l_SubmitName && l_CanCreate &&
              m_PendingCreationAction) {
            AssetCreation::Context l_Context;
            l_Context.directoryPath = m_CreationDirectoryPath;
            if (m_PendingCreationAction->create) {
              m_PendingCreationAction->create(l_Context,
                                              m_CreationName);
            }
            m_PendingCreationAction = nullptr;
            ImGui::CloseCurrentPopup();
          }
          ImGui::SameLine();
          if (ImGui::Button("Cancel")) {
            m_PendingCreationAction = nullptr;
            ImGui::CloseCurrentPopup();
          }

          ImGui::EndPopup();
        }

        if (m_PendingCreationAction &&
            ImGui::BeginPopup("AssetCreationCustomDialog")) {
          if (m_PendingCreationAction->render_dialog) {
            AssetCreation::DialogContext l_Context;
            l_Context.context.directoryPath = m_CreationDirectoryPath;
            l_Context.popupId = "AssetCreationCustomDialog";
            m_PendingCreationAction->render_dialog(l_Context);
          }
          ImGui::EndPopup();
        }

        ImGui::EndChild();
      }
      ImGui::EndGroup();

      ImGui::End();
    }

  } // namespace Editor
} // namespace Low

#undef UPDATE_INTERVAL
