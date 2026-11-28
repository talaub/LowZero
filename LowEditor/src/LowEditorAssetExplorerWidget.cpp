#include "LowEditorAssetExplorerWidget.h"

#include "LowEditorTypeEditor.h"
#include "LowGui.h"
#include "LowGuiButtons.h"
#include "LowUtilAssetManager.h"
#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "imgui.h"

namespace Low {
  namespace Editor {
    static const char *g_CreatePopupId = "###AssetExplorerCreate";

    AssetExplorerWidget::AssetExplorerWidget(
        const Util::String &p_Title, const u16 p_TypeId,
        const Util::Identifier p_AssetTypeIdentifier)
        : m_Title(p_Title),
          m_AssetTypeIdentifier(p_AssetTypeIdentifier)
    {
      m_TypeInfo = Util::Handle::get_type_info(p_TypeId);

      for (auto &[i_Name, i_Prop] : m_TypeInfo.properties) {
        if (i_Name == N(name)) {
          m_NamePropertyInfo = i_Prop;
          break;
        }
      }
    }

    void AssetExplorerWidget::render(float p_Delta)
    {
      if (!m_AssetType) {
        m_AssetType = find_asset_type(m_AssetTypeIdentifier);
      }

      ImGui::SetNextWindowSize(ImVec2(300, 400),
                               ImGuiCond_FirstUseEver);
      ImGui::Begin(m_Title.c_str(), &m_Open);

      if (Gui::AddButton("Create")) {
        m_NewName = Util::Name();
        ImGui::OpenPopup(g_CreatePopupId);
      }

      render_create_popup();

      if (m_AssetType) {
        Util::Handle *l_Instances = m_TypeInfo.get_living_instances();
        const u32 l_InstanceCount = m_TypeInfo.get_living_count();

        const bool l_UseCards = m_AssetType->provides_editor_image();
        const u32 l_Columns = LOW_MATH_MAX(
            1, (int)((ImGui::GetContentRegionAvail().x +
                      LOW_EDITOR_SPACING) /
                     (g_AssetCardSize.x + LOW_EDITOR_SPACING)));

        for (u32 i = 0; i < l_InstanceCount; ++i) {
          Util::Handle i_Handle = l_Instances[i];

          const AssetCardResult i_Result = render_instance(i_Handle);

          if (i_Result.doubleClicked) {
            m_AssetType->open_handle(i_Handle);
          }
          if (i_Result.rightClicked) {
            m_ContextMenuHandle = i_Handle;
            ImGui::OpenPopup("AssetTypeActionContextMenu");
          }

          if (l_UseCards && (i + 1) % l_Columns != 0) {
            ImGui::SameLine(0.0f, LOW_EDITOR_SPACING);
          }
        }

        TypeEditor::render_context_menu(
            "AssetTypeActionContextMenu", m_ContextMenuHandle,
            TypeActionSurface::AssetExplorerContextMenu);
      }
      ImGui::End();
    }

    AssetCardResult
    AssetExplorerWidget::render_instance(Util::Handle p_Handle)
    {
      Util::Name l_Name;
      m_NamePropertyInfo.get(p_Handle, &l_Name);

      return asset_element(*m_AssetType, p_Handle, l_Name.c_str());
    }

    void AssetExplorerWidget::render_create_popup()
    {
      ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                              ImGuiCond_Appearing,
                              ImVec2(0.5f, 0.5f));

      Util::String l_Title = "Create ";
      l_Title += m_AssetType ? m_AssetType->get_display_name()
                             : Util::String("new");
      l_Title += g_CreatePopupId;

      if (!ImGui::BeginPopupModal(
              l_Title.c_str(), nullptr,
              ImGuiWindowFlags_AlwaysAutoResize |
                  ImGuiWindowFlags_NoSavedSettings)) {
        return;
      }

      // Focus the input once, when the popup opens
      if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
      }

      ImGui::SetNextItemWidth(300.0f);
      Gui::NameInput("name", m_NewName, 128);

      const bool l_Submitted =
          ImGui::IsKeyPressed(ImGuiKey_Enter) ||
          ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);

      ImGui::Spacing();

      const bool l_CanCreate =
          m_NewName.is_valid() && m_NewName.c_str()[0] != '\0';
      const bool l_Clicked = Gui::AddButton("Create", !l_CanCreate);

      ImGui::SameLine();

      const bool l_Cancelled = Gui::Button("Cancel") ||
                               ImGui::IsKeyPressed(ImGuiKey_Escape);

      if ((l_Clicked || l_Submitted) && l_CanCreate) {
        create_instance(m_NewName);
        ImGui::CloseCurrentPopup();
      } else if (l_Cancelled) {
        ImGui::CloseCurrentPopup();
      }

      ImGui::EndPopup();
    }

    void AssetExplorerWidget::create_instance(const Util::Name p_Name)
    {
      Util::Handle l_NewHandle =
          Util::AssetManager::_create(m_TypeInfo.typeId, p_Name);
      Util::AssetManager::_save(l_NewHandle);
    }
  } // namespace Editor
} // namespace Low