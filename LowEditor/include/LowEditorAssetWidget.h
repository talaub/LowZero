#pragma once

#include "LowEditorAssets.h"
#include "LowEditorWidget.h"

#include "LowEditorAssetCreation.h"

#include "LowUtilHandle.h"
#include "LowUtilFileSystem.h"

struct ImRect;

namespace Low {
  namespace Editor {
    struct AssetWidget : public Widget
    {
      AssetWidget();

      void render(float p_Delta) override;

      static void save_prefab_asset(Util::Handle p_Handle);

    protected:
      Util::Handle m_ContextMenuHandle;
      AssetCreation::Action *m_PendingCreationAction;
      Util::String m_CreationDirectoryPath;
      Util::Name m_CreationName;

      bool m_Initialized = false;

      AssetDirectoryId m_SelectedDirectory;

      void
      render_directory_list(const AssetDirectoryId p_DirectoryId,
                            const Util::String p_DisplayName = "",
                            const bool p_DefaultOpen = false);

      void render_directory_content(
          const AssetDirectoryId p_AssetDirectoryId);

      bool m_ShowDirectories = true;
    };
  } // namespace Editor
} // namespace Low
