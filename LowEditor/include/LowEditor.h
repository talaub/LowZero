#pragma once

#include "LowEditorApi.h"

#include "LowEditorChangeList.h"

#include "LowEditorMainWindow.h"
#include "LowMath.h"
#include "LowRendererEditorImage.h"

#include "LowCoreEntity.h"

#include "LowUtilEnums.h"
#include "LowUtilFileSystem.h"
#include "LowUtilHandle.h"

#define LOW_SELECTION(x)                                             \
  const Low::Util::List<Low::Util::Handle> &x =                      \
      Low::Editor::get_selected_handles();

namespace Low {
  namespace Editor {
    struct DetailsWidget;
    struct EditingWidget;
    struct FlodeWidget;
    struct TypeMetadata;
    struct EnumMetadata;
    struct Widget;

    // LEGACY: old hardcoded enum, remove with the asset widget
    // migration to AssetTypeMetadata
    enum class AssetType
    {
      File,
      Material,
      Mesh,
      Model,
      Script,
      Flode,
      Texture,
      Font,
      UiWidget,
      Skeleton,
      AnimClip,
      VisualScript
    };

    LOW_STRUCT()
    struct UserCodeSettings
    {
      LOW_FIELD()
      Util::String path_to_editor = "";
    };

    LOW_EDITOR_API Util::List<Util::Handle> const &
    get_selected_handles();
    bool LOW_EDITOR_API is_entity_selected(Core::Entity p_Entity);
    bool LOW_EDITOR_API is_selected(Util::Handle p_Handle);
    void LOW_EDITOR_API set_selected_entity(Core::Entity p_Entity);
    void LOW_EDITOR_API set_selected_handle(Util::Handle p_Handle);

    void LOW_EDITOR_API set_focused_widget(Widget *p_Widget);

    void LOW_EDITOR_API add_selection(Util::Handle p_Handle,
                                      const bool p_AllowMix = false);
    void LOW_EDITOR_API add_entity_selection(
        Core::Entity p_Handle, const bool p_AllowMix = false);

    void LOW_EDITOR_API initialize();
    void LOW_EDITOR_API cleanup();
    void LOW_EDITOR_API tick(float p_Delta,
                             Util::EngineState p_State);

    void LOW_EDITOR_API load_user_settings();

    void LOW_EDITOR_API set_user_setting(Util::Name p_Name,
                                         Util::Variant p_Variant);
    Util::Variant LOW_EDITOR_API get_user_setting(Util::Name p_Name);

    void LOW_EDITOR_API save_user_settings();

    Util::String LOW_EDITOR_API prettify_name(Util::Name p_Name);
    Util::String LOW_EDITOR_API prettify_name(Util::String p_String);
    Util::String LOW_EDITOR_API
    technify_string(Util::String p_String);
    Util::Name LOW_EDITOR_API
    get_unique_entity_name(Util::String p_Name);
    Util::Name LOW_EDITOR_API
    get_unique_entity_name(const char *p_Name);
    Util::Name LOW_EDITOR_API
    get_unique_entity_name(Util::Name p_Name);

    LOW_EDITOR_API ChangeList &get_global_changelist();

    void LOW_EDITOR_API duplicate(Util::List<Util::Handle> p_Handles);

    void register_editor_job(Util::String p_Title,
                             std::function<void()> p_Func);

    void LOW_EDITOR_API register_widget(Low::Util::String p_Path,
                                        Widget *p_Widget,
                                        bool p_DefaultOpen = false);

    Util::Map<u16, TypeMetadata> &get_type_metadata();
    LOW_EDITOR_API TypeMetadata &get_type_metadata(uint16_t p_TypeId);
    LOW_EDITOR_API EnumMetadata &
    get_enum_metadata(Util::Name p_EnumTypeName);
    LOW_EDITOR_API EnumMetadata &get_enum_metadata(u16 p_EnumId);

    bool LOW_EDITOR_API is_editor_job_in_progress();
    Util::String LOW_EDITOR_API get_active_editor_job_name();

    void LOW_EDITOR_API open_file_in_code_editor(Util::String p_Path);

    void LOW_EDITOR_API open_vs_file(const Util::String &p_Path);

    void LOW_EDITOR_API close_widget(Widget *p_Widget);

    void LOW_EDITOR_API
    delete_file_if_exists(Low::Util::String p_Path);

    void LOW_EDITOR_API open_widget_for_handle(Util::Handle p_Handle);

    Math::Color get_color_for_asset_type(
        const Util::Identifier p_AssetTypeIdentifier);
    Util::String
    get_asset_type_name(const Util::Identifier p_AssetTypeIdentifier);
    Renderer::EditorImage get_editor_image_for_asset_type(
        const Util::Identifier p_AssetTypeIdentifier);

    namespace History {
      Transaction LOW_EDITOR_API
      create_handle_transaction(Util::Handle p_Handle);
      Transaction LOW_EDITOR_API
      destroy_handle_transaction(Util::Handle p_Handle);
    } // namespace History

  } // namespace Editor
} // namespace Low

#include "LowEditor.gen.h"
