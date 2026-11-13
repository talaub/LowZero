#include "LowEditorSettingsWidget.h"

#include "LowGuiThemes.h"
#include "LowGuiIcons.h"
#include "LowGuiFonts.h"
#include "LowGuiButtons.h"

#include "LowEditorGui.h"
#include "LowEditorPropertyEditors.h"
#include "LowEditor.h"

#include "imgui.h"

namespace Low {
  namespace Editor {
    static const ImVec2 g_SettingsWindowSize(600.0f, 520.0f);

    void SettingsWidget::render(float p_Delta)
    {

      ImGuiViewport *l_Viewport = ImGui::GetMainViewport();
      ImGui::SetNextWindowSize(g_SettingsWindowSize,
                               ImGuiCond_Always);
      ImGui::SetNextWindowPos(l_Viewport->GetCenter(),
                              ImGuiCond_Appearing,
                              ImVec2(0.5f, 0.5f));

      const ImGuiWindowFlags l_Flags =
          ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
          ImGuiWindowFlags_NoDocking |
          ImGuiWindowFlags_NoSavedSettings;
      ImGui::Begin(m_Title.c_str(), &m_Open, l_Flags);

      render_header();

      ImGui::BeginChild("LeftPanel", ImVec2(m_LeftWidth, 0.0f),
                        ImGuiChildFlags_Borders);
      {
        render_left();
      }

      ImGui::EndChild();

      ImGui::SameLine();
      ImGui::BeginChild("RightPanel", ImVec2(0, 0),
                        ImGuiChildFlags_Borders);
      {
        render_right();
      }
      ImGui::EndChild();

      ImGui::End();
    }

    void SettingsWidget::render_header()
    {
      if (Gui::Button("Save", false, LOW_GUI_ICON_SAVE,
                      Gui::theme_get_current().save)) {
        save();
      }
    }

    void SettingsWidget::render_left()
    {
      for (auto &[i_Category, i_Entries] : m_Store.categories) {

        ImGui::PushFont(
            Gui::Fonts::UI(21.0f, Gui::Fonts::Weight::Bold));
        ImGui::Text(i_Category.c_str());
        ImGui::PopFont();
        for (const Util::Name i_EntryName : i_Entries) {
          Util::SettingsEntry &i_Entry =
              m_Store.stored_entries[i_EntryName];

          if (ImGui::Selectable(i_Entry.title.c_str(),
                                i_EntryName == m_SelectedEntry)) {
            m_SelectedEntry = i_EntryName;
          }
        }
      }
    }

    void SettingsWidget::render_right()
    {
      if (!m_SelectedEntry.is_valid()) {
        return;
      }

      auto l_Pos = m_Store.stored_entries.find(m_SelectedEntry);

      if (l_Pos == m_Store.stored_entries.end()) {
        return;
      }

      ImGui::PushFont(
          Gui::Fonts::UI(23.0f, Gui::Fonts::Weight::Bold));
      ImGui::Text(l_Pos->second.title.c_str());
      ImGui::PopFont();

      ImGui::Dummy(ImVec2(0, 5));

      ImGui::Separator();

      PropertyEditors::render_struct_editor_standalone(
          l_Pos->second.struct_info.identifier, l_Pos->second.ptr);
    }

    void UserSettingsWidget::save()
    {
      save_user_settings();
    }
  } // namespace Editor
} // namespace Low
