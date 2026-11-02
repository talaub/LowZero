#pragma once

#include "LowEditorWidget.h"
#include "LowUtilSettings.h"

namespace Low {
  namespace Editor {
    struct SettingsWidget : public Widget
    {
      SettingsWidget(const Util::String &p_Title,
                     Util::SettingsStore &p_Store)
          : m_Store(p_Store), m_Title(p_Title)
      {
      }

      void render(float p_Delta) override;
      void render_header();

      void render_left();
      void render_right();

      virtual void save() = 0;

    protected:
      Util::SettingsStore &m_Store;
      float m_LeftWidth = 175;
      Util::Name m_SelectedEntry;
      Util::String m_Title;
    };

    struct UserSettingsWidget : public SettingsWidget
    {
      UserSettingsWidget(const Util::String &p_Title,
                         Util::SettingsStore &p_Store)
          : SettingsWidget(p_Title, p_Store)
      {
      }
      virtual void save() override;
    };
  } // namespace Editor
} // namespace Low
