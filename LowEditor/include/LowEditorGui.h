#pragma once

#include "LowEditorApi.h"

#include "LowEditorWidget.h"
#include "LowEditorMetadata.h"
#include "LowGuiFonts.h"
#include "LowUtilName.h"
#include "LowUtilHandle.h"
#include "LowUtilFileSystem.h"
#include "LowEditor.h"

#include <imgui.h>

#define LOW_EDITOR_SPACING 8.0f
#define LOW_EDITOR_LABEL_WIDTH_REL 0.27f
#define LOW_EDITOR_LABEL_HEIGHT_ABS 20.0f

#define TO_VEC2(IV2) Low::Math::Vector2(IV2.x, IV2.y)
#define FROM_VEC2(LV2) ImVec2(LV2.x, LV2.y)

namespace Low {
  namespace Editor {

    struct AssetCardResult
    {
      bool clicked = false;
      bool doubleClicked = false;
      bool rightClicked = false;
      bool hovered = false;
    };

    struct CollectionListResult
    {
      bool added = false;
    };

    extern const ImVec2 g_AssetCardSize;

    Util::String FileExplorer();

    void drag_handle(Util::Handle p_Handle);

    bool LOW_EDITOR_API
    TreeNodeBehavior(ImGuiID id, ImGuiTreeNodeFlags flags,
                     const char *label, const char *label_end = NULL);

    AssetCardResult asset_card(const AssetFileId p_Id);
    AssetCardResult asset_card(const AssetFile &p_AssetFile);
    AssetCardResult folder_card(const AssetDirectoryId p_Id);
    AssetCardResult folder_card(const AssetDirectory &p_Directory);
    AssetCardResult asset_row(const AssetTypeMetadata &p_AssetType,
                              Util::Handle p_Handle,
                              const char *p_Name);

    // Renders a card or a row, depending on the asset type
    AssetCardResult
    asset_element(const AssetTypeMetadata &p_AssetType,
                  Util::Handle p_Handle, const char *p_Name);

    CollectionListResult
    collection_list(Util::Function<void()> p_Content,
                    const bool p_AllowAdd,
                    const Util::String &p_AddTest,
                    const bool p_DisplayCount, const int p_Count);

    struct ToolbarState
    {
      bool CompileSuccess = true;
      bool Simulating = false;
      bool HasUnsavedChanges = false;

      float ZoomAmount = 1.0f;
      std::string BlueprintName = "BP_PlayerController";
    };
    void Toolbar(ToolbarState &p_State);

    void LOW_EDITOR_API Rename(const char *p_Id,
                               Util::Handle p_Handle);
    bool LOW_EDITOR_API RenamePopup(const char *p_Id);

  } // namespace Editor
} // namespace Low
