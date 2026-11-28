#pragma once

#include "LowEditorWidget.h"
#include "LowEditorMetadata.h"
#include "LowEditorGui.h"

#include "LowUtilHandle.h"

namespace Low {
  namespace Editor {
    struct LOW_EDITOR_API AssetExplorerWidget : public Widget
    {
      AssetExplorerWidget(
          const Util::String &p_Title, const u16 p_TypeId,
          const Util::Identifier p_AssetTypeIdentifier);

      void render(float p_Delta) override;

    protected:
      Util::String m_Title;

      const Util::Identifier m_AssetTypeIdentifier;
      Util::RTTI::TypeInfo m_TypeInfo;
      Util::RTTI::PropertyInfo m_NamePropertyInfo;

      const AssetTypeMetadata *m_AssetType = nullptr;

      Util::Handle m_ContextMenuHandle = Util::Handle::DEAD;

      Util::Name m_NewName;

      AssetCardResult render_instance(Util::Handle p_Handle);

      void render_create_popup();
      void create_instance(const Util::Name p_Name);
    };
  } // namespace Editor
} // namespace Low