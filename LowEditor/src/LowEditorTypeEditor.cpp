#include "LowEditorTypeEditor.h"

#include "LowEditor.h"
#include "LowEditorMetadata.h"
#include "LowEditorPropertyEditors.h"
#include "LowEditorGui.h"
#include "LowEditorAssetWidget.h"
#include "LowEditorNotifications.h"

#include "LowUtilAssert.h"
#include "LowUtilAssetManager.h"
#include "LowUtilContainers.h"
#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "imgui.h"

#include "LowUtilHashing.h"
#include "LowUtil.h"
#include "LowUtilString.h"

#include "LowGuiThemes.h"
#include "LowGuiIcons.h"

#include "LowCore.h"
#include "LowCorePrefab.h"
#include "LowCorePrefabInstance.h"
#include <algorithm>
#include <memory>

#define TYPE_MANAGER_HANDLER(eventname)                              \
  void TypeEditor::handle_##eventname(Util::Handle p_Handle,         \
                                      TypeMetadata &p_Metadata)      \
  {                                                                  \
    auto l_Entry = g_EventHandlers.find(p_Metadata.typeId);          \
    if (l_Entry != g_EventHandlers.end()) {                          \
      l_Entry->second->eventname(p_Handle, p_Metadata);              \
    } else {                                                         \
      TypeEventHandler l_Handler;                                    \
      l_Handler.eventname(p_Handle, p_Metadata);                     \
    }                                                                \
  }                                                                  \
  void TypeEditor::handle_##eventname(Util::Handle p_Handle)         \
  {                                                                  \
    TypeMetadata l_Metadata =                                        \
        get_type_metadata(p_Handle.get_type());                      \
    handle_##eventname(p_Handle, l_Metadata);                        \
  }

namespace Low {
  namespace Editor {
    Util::Map<u16, TypeEditorFactory *> g_Factories;
    Util::Map<u16, TypeEventHandler *> g_EventHandlers;

    Util::Map<u16, Util::List<TypeAction>> g_Actions;

    Util::Map<u16, Util::Map<Util::Name, Util::List<PropertyAction>>>
        g_PropertyActions;

    static Util::Map<Util::TypeIdentifier, StructPropertyEditorFn>
        g_StructPropertyEditors;
    static Util::Map<Util::TypeIdentifier, StructPropertyEditorFn>
        g_StructVariantPropertyEditors;

    TYPE_MANAGER_HANDLER(after_add)
    TYPE_MANAGER_HANDLER(before_delete)
    TYPE_MANAGER_HANDLER(before_save)
    TYPE_MANAGER_HANDLER(after_save)

    static inline bool has_flag(TypeActionFlags value,
                                TypeActionFlags flag)
    {
      return static_cast<u32>(value & flag) != 0;
    }

    static bool
    is_surface_compatible(const TypeActionSurface p_Surface,
                          const TypeActionSurface p_ActionSurfaces,
                          const TypeActionFlags p_TypeActionFlags)
    {
      return has_flag(p_TypeActionFlags,
                      TypeActionFlags::ContextMenu) &&
             static_cast<u32>(p_Surface & p_ActionSurfaces) != 0;
    }

    static inline bool has_flag(PropertyActionFlags value,
                                PropertyActionFlags flag)
    {
      return static_cast<u32>(value & flag) != 0;
    }

    static bool is_surface_compatible(
        const PropertyActionSurface p_Surface,
        const PropertyActionFlags p_PropertyActionFlags)
    {
      if (p_Surface == PropertyActionSurface::DetailsPanel) {
        return has_flag(p_PropertyActionFlags,
                        PropertyActionFlags::ContextMenu) ||
               has_flag(p_PropertyActionFlags,
                        PropertyActionFlags::RowIndicator);
      }

      return false;
    }

    void TypeEditor::register_action(const u16 p_TypeId,
                                     const TypeAction &p_TypeAction)
    {
      g_Actions[p_TypeId].push_back(p_TypeAction);
    }

    void TypeEditor::register_property_action(
        const u16 p_TypeId, const Util::Name p_PropertyName,
        const PropertyAction &p_Action)
    {
      g_PropertyActions[p_TypeId][p_PropertyName].push_back(p_Action);
    }

    void TypeEditor::collect_property_actions(
        Util::Handle p_Handle, const Util::Name p_PropertyName,
        const PropertyActionSurface p_Surface,
        Util::List<PropertyAction *> &p_Actions)
    {
      if (!p_Handle.is_registered_type()) {
        return;
      }

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());
      if (!l_TypeInfo.is_alive(p_Handle)) {
        return;
      }

      auto l_TypePos = g_PropertyActions.find(p_Handle.get_type());

      if (l_TypePos == g_PropertyActions.end()) {
        return;
      }

      auto l_PropertyPos = l_TypePos->second.find(p_PropertyName);

      if (l_PropertyPos == l_TypePos->second.end()) {
        return;
      }

      PropertyActionContext i_Context;
      i_Context.handle = p_Handle;
      i_Context.propertyName = p_PropertyName;
      i_Context.surface = p_Surface;

      for (PropertyAction &i_Action : l_PropertyPos->second) {
        bool i_Display =
            is_surface_compatible(p_Surface, i_Action.flags);

        if (i_Display && i_Action.is_visible) {
          i_Display = i_Action.is_visible(i_Context);
        }

        if (i_Display) {
          p_Actions.push_back(&i_Action);
        }
      }
    }

    void
    TypeEditor::collect_actions(Util::Handle p_Handle,
                                const TypeActionSurface p_Surface,
                                Util::List<TypeAction *> &p_Actions)
    {
      if (!p_Handle.is_registered_type()) {
        return;
      }

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());
      if (!l_TypeInfo.is_alive(p_Handle)) {
        return;
      }

      auto l_TypePos = g_Actions.find(p_Handle.get_type());

      if (l_TypePos == g_Actions.end()) {
        return;
      }

      TypeActionContext i_Context;
      i_Context.handle = p_Handle;
      i_Context.surface = p_Surface;

      for (TypeAction &i_Action : l_TypePos->second) {
        bool i_Display = is_surface_compatible(
            p_Surface, i_Action.surfaces, i_Action.flags);

        if (i_Display && i_Action.is_visible) {
          i_Display = i_Action.is_visible(i_Context);
        }

        if (i_Display) {
          p_Actions.push_back(&i_Action);
        }
      }
    }

    bool
    TypeEditor::render_context_menu(const char *p_PopupId,
                                    Util::Handle p_Handle,
                                    const TypeActionSurface p_Surface)
    {
      if (!ImGui::BeginPopup(p_PopupId)) {
        return false;
      }

      TypeActionContext l_Context;
      l_Context.handle = p_Handle;
      l_Context.surface = p_Surface;

      Util::List<TypeAction *> l_Actions;
      collect_actions(p_Handle, p_Surface, l_Actions);

      std::sort(
          l_Actions.begin(), l_Actions.end(),
          [](const TypeAction *p_Left, const TypeAction *p_Right) {
            return p_Left->priority < p_Right->priority;
          });

      if (l_Actions.empty()) {
        ImGui::MenuItem("No actions", nullptr, false, false);
      }

      for (TypeAction *i_Action : l_Actions) {
        bool i_Enabled = true;
        if (i_Action->is_enabled) {
          i_Enabled = i_Action->is_enabled(l_Context);
        }

        Util::String i_Label;
        if (!i_Action->icon.empty()) {
          i_Label += i_Action->icon;
          i_Label += " ";
        }
        i_Label += i_Action->label;

        if (ImGui::MenuItem(i_Label.c_str(), nullptr, false,
                            i_Enabled)) {
          if (i_Action->execute) {
            i_Action->execute(l_Context);
          }
        }
      }

      ImGui::EndPopup();
      return true;
    }

    bool TypeEditor::render_property_context_menu(
        const char *p_PopupId, Util::Handle p_Handle,
        const Util::Name p_PropertyName,
        const PropertyActionSurface p_Surface)
    {
      if (!ImGui::BeginPopup(p_PopupId)) {
        return false;
      }

      PropertyActionContext l_Context;
      l_Context.handle = p_Handle;
      l_Context.propertyName = p_PropertyName;
      l_Context.surface = p_Surface;

      Util::List<PropertyAction *> l_Actions;
      collect_property_actions(p_Handle, p_PropertyName, p_Surface,
                               l_Actions);

      std::sort(l_Actions.begin(), l_Actions.end(),
                [](const PropertyAction *p_Left,
                   const PropertyAction *p_Right) {
                  return p_Left->priority < p_Right->priority;
                });

      bool i_AnyMenuItem = false;

      for (PropertyAction *i_Action : l_Actions) {
        if (!has_flag(i_Action->flags,
                      PropertyActionFlags::ContextMenu)) {
          continue;
        }

        i_AnyMenuItem = true;

        bool i_Enabled = true;
        if (i_Action->is_enabled) {
          i_Enabled = i_Action->is_enabled(l_Context);
        }

        Util::String i_Label;
        if (!i_Action->icon.empty()) {
          i_Label += i_Action->icon;
          i_Label += " ";
        }
        i_Label += i_Action->label;

        if (ImGui::MenuItem(i_Label.c_str(), nullptr, false,
                            i_Enabled)) {
          if (i_Action->execute) {
            i_Action->execute(l_Context);
          }
        }
      }

      if (!i_AnyMenuItem) {
        ImGui::MenuItem("No actions", nullptr, false, false);
      }

      ImGui::EndPopup();
      return true;
    }

    void TypeEditor::register_factory_for_type(
        u16 p_TypeId, TypeEditorFactory *p_Factory)
    {
      auto l_Entry = g_Factories.find(p_TypeId);
      if (l_Entry != g_Factories.end()) {
        LOW_LOG_WARN << "There is already a type editor factory "
                        "registered for "
                     << p_TypeId << LOW_LOG_END;
        return;
      }

      g_Factories[p_TypeId] = p_Factory;
    }

    void TypeEditor::register_event_handler_for_type(
        u16 p_TypeId, TypeEventHandler *p_Handler)
    {
      auto l_Entry = g_EventHandlers.find(p_TypeId);
      if (l_Entry != g_EventHandlers.end()) {
        LOW_LOG_WARN << "There is already a type event handler "
                        "registered for "
                     << p_TypeId << LOW_LOG_END;
        return;
      }

      g_EventHandlers[p_TypeId] = p_Handler;
    }

    bool TypeEditor::has_factory(u16 p_TypeId)
    {
      return g_Factories.find(p_TypeId) == g_Factories.end();
    }

    TypeEditor *TypeEditor::create(Util::Handle p_Handle)
    {
      auto l_Entry = g_Factories.find(p_Handle.get_type());
      if (l_Entry != g_Factories.end()) {
        return l_Entry->second->create(p_Handle);
      }

      return new TypeEditor(p_Handle);
    }

    std::unique_ptr<TypeEditor>
    TypeEditor::create_unique(Util::Handle p_Handle)
    {
      auto l_Entry = g_Factories.find(p_Handle.get_type());
      if (l_Entry != g_Factories.end()) {
        return l_Entry->second->create_unique(p_Handle);
      }

      return std::make_unique<TypeEditor>(p_Handle);
    }

    bool TypeEditor::show_line(const Util::String p_Label,
                               Util::Function<bool()> p_Function)
    {
      return PropertyEditors::render_line(p_Label, p_Function);
    }

    bool TypeEditor::show_line(const Util::String p_Label,
                               const Util::String p_Content)
    {
      return PropertyEditors::render_line(
          p_Label, [p_Content]() -> bool {
            ImGui::Text(p_Content.c_str());
            return false;
          });
    }

    bool TypeEditor::show_editor(Util::Name p_PropertyName)
    {
      /*
      PropertyMetadataBase l_PropBase =
          m_Metadata.find_property_base_by_name(p_PropertyName);

      show_line(l_PropBase.friendlyName.c_str(),
                [&, p_PropertyName]() -> bool {
                  PropertyEditors::render_editor(m_Handle,
                                                 p_PropertyName);
                  return false;
                });
                */
      return PropertyEditors::render_editor(m_Handle, p_PropertyName);
    }

    void TypeEditor::cleanup_registered_types()
    {
      for (auto it : g_Factories) {
        delete it.second;
      }

      g_Factories.clear();

      for (auto it : g_EventHandlers) {
        delete it.second;
      }

      g_EventHandlers.clear();
    }

    void TypeEditor::show()
    {
      render(LOW_DELTA_TIME);
    }

    void TypeEditor::render(const float p_Delta)
    {
      default_render(p_Delta);
    }

    void TypeEditor::default_render(const float p_Delta)
    {
      uint32_t l_Id = 0;
      static Util::Name l_EntityName = N(entity);

      DiffTracker l_DiffTracker(m_Handle);

      for (auto it = m_Metadata.properties.begin();
           it != m_Metadata.properties.end(); ++it) {
        Util::String i_Id =
            LOW_TO_STRING(l_Id) + LOW_TO_STRING(m_Metadata.typeId);
        ImGui::PushID(std::stoul(i_Id.c_str()));

        PropertyMetadata l_PropMetadata = *it;

        l_Id++;

        Util::RTTI::PropertyInfo &i_PropInfo = it->propInfo;
        if (i_PropInfo.editorProperty) {
          show_editor(l_PropMetadata.name);
        }
        ImGui::PopID();
        // Saved the code after this continue statement in case we
        // need it later
        continue;

        if (i_PropInfo.editorProperty) {
          ImVec2 l_Pos = ImGui::GetCursorScreenPos();
          float l_FullWidth = ImGui::GetContentRegionAvail().x;
          float l_LabelWidth =
              l_FullWidth * LOW_EDITOR_LABEL_WIDTH_REL;
          float l_LabelHeight = 20.0f;

          if (it->enumType ||
              i_PropInfo.type == Util::RTTI::PropertyType::ENUM) {
            PropertyEditors::render_enum_selector(l_PropMetadata,
                                                  m_Handle);
          } else if (i_PropInfo.type ==
                     Util::RTTI::PropertyType::HANDLE) {
            PropertyEditors::render_handle_selector(l_PropMetadata,
                                                    m_Handle);
          } else {
            PropertyEditors::render_editor(
                l_PropMetadata, m_Handle,
                i_PropInfo.get_return(m_Handle));
          }
          ImVec2 l_PosNew = ImGui::GetCursorScreenPos();

          Util::String i_InvisButtonId = "IVB_";
          i_InvisButtonId += i_PropInfo.name.c_str() + i_Id;

          ImGui::SetCursorScreenPos(l_Pos);

          ImGui::InvisibleButton(i_InvisButtonId.c_str(),
                                 {l_LabelWidth, l_LabelHeight});
          if (ImGui::BeginPopupContextItem(i_InvisButtonId.c_str())) {
            if (m_Metadata.typeInfo.component) {
              Core::Entity i_Entity;
              m_Metadata.typeInfo.properties[l_EntityName].get(
                  m_Handle, &i_Entity);
              if (i_Entity.has_component(
                      Core::Component::PrefabInstance::type_id())) {
                Core::Component::PrefabInstance i_Instance =
                    i_Entity.get_component(
                        Core::Component::PrefabInstance::type_id());
                if (i_Instance.get_prefab().is_alive()) {
                  if (i_Instance.get_overrides().find(
                          m_Metadata.typeId) !=
                      i_Instance.get_overrides().end()) {
                    if (std::find(
                            i_Instance
                                .get_overrides()[m_Metadata.typeId]
                                .begin(),
                            i_Instance
                                .get_overrides()[m_Metadata.typeId]
                                .end(),
                            i_PropInfo.name) !=
                        i_Instance.get_overrides()[m_Metadata.typeId]
                            .end()) {
                      if (ImGui::MenuItem("Apply to prefab")) {
                        i_Instance.get_prefab().apply(
                            m_Handle, i_PropInfo.name);
                        Core::Prefab i_Prefab =
                            i_Instance.get_prefab();
                        while (Core::Prefab(
                                   i_Prefab.get_parent().get_id())
                                   .is_alive()) {
                          i_Prefab = i_Prefab.get_parent().get_id();
                        }
                        AssetWidget::save_prefab_asset(i_Prefab);
                      }
                    }
                  }
                }
              }
            }
            ImGui::EndPopup();
          }
          ImGui::SetCursorScreenPos(l_PosNew);
        }
        ImGui::PopID();
      }
      for (auto it = m_Metadata.virtualProperties.begin();
           it != m_Metadata.virtualProperties.end(); ++it) {
        Util::String i_Id =
            LOW_TO_STRING(l_Id) + LOW_TO_STRING(m_Metadata.typeId);
        ImGui::PushID(std::stoul(i_Id.c_str()));

        VirtualPropertyMetadata l_PropMetadata = *it;

        l_Id++;

        if (l_PropMetadata.editor) {
          show_editor(l_PropMetadata.name);
        }
        ImGui::PopID();
      }
    }

    static Util::String get_asset_path(const Util::Handle p_Handle,
                                       TypeMetadata &p_Metadata)
    {
      Util::String l_LowerCase = p_Metadata.name.c_str();
      l_LowerCase.make_lower();

      if (p_Metadata.hasUniqueId) {
        Util::String l_SavePath =
            Util::get_project().dataPath + "/assets/" + l_LowerCase +
            "/" +
            Util::hash_to_string(p_Metadata.get_unique_id(p_Handle)) +
            "." + l_LowerCase + ".yaml";
        return l_SavePath;
      }

      Util::RTTI::PropertyInfo l_NamePropertyInfo =
          p_Metadata.typeInfo.properties[N(name)];

      // Read name from handle and convert to string
      Util::Name l_Name;
      l_NamePropertyInfo.get(p_Handle, &l_Name);
      Util::String l_NameString = l_Name.c_str();

      Util::String l_SavePath =
          Util::get_project().dataPath + "/assets/" + l_LowerCase +
          "/" + l_NameString + "." + l_LowerCase + ".yaml";

      return l_SavePath;
    }

    void TypeEditor::save(Util::Handle p_Handle,
                          TypeMetadata &p_Metadata)
    {
      handle_before_save(p_Handle);

      if (Util::AssetManager::supports_saving(p_Handle)) {
        Util::AssetManager::save(p_Handle);
      } else {
        // Contains the name of the type in lowercase
        Util::String l_SavePath =
            get_asset_path(p_Handle, p_Metadata);

        Util::Serial::Node l_Node;
        p_Metadata.typeInfo.serialize(p_Handle, l_Node);

        Util::Serial::write_yaml_file(l_SavePath.c_str(), l_Node);
      }

      LOW_LOG_INFO << "Saved " << p_Metadata.typeInfo.name
                   << LOW_LOG_END;

      {
        Util::RTTI::PropertyInfo l_NamePropertyInfo =
            p_Metadata.typeInfo.properties[N(name)];

        // Read name from handle and convert to string
        Util::Name l_Name;
        l_NamePropertyInfo.get(p_Handle, &l_Name);
        Util::String l_NameString = l_Name.c_str();

        Util::String l_NotificationSubtitle = p_Metadata.friendlyName;
        l_NotificationSubtitle += " '";
        l_NotificationSubtitle += l_NameString;
        l_NotificationSubtitle += "'";

        push_notification(LOW_GUI_ICON_SAVE, "Saved",
                          l_NotificationSubtitle, "", 5.0f,
                          Gui::theme_get_current().save);
      }

      handle_after_save(p_Handle);
    }

    void TypeEditor::save(Util::Handle p_Handle)
    {
      save(p_Handle, get_type_metadata(p_Handle.get_type()));
    }

    void TypeEditor::save()
    {
      save(m_Handle, m_Metadata);
    }

    void register_struct_property_editor(
        const Util::TypeIdentifier p_Identifier,
        StructPropertyEditorFn p_Fn)
    {
      LOW_EXPECT_RETURN(
          Util::is_struct_registered(p_Identifier),
          "To register a property editor for a struct the struct "
          "identifier needs to be registered first.");

      g_StructPropertyEditors[p_Identifier] = p_Fn;
    }

    void register_struct_variant_property_editor(
        const Util::TypeIdentifier p_Identifier,
        StructPropertyEditorFn p_Fn)
    {
      LOW_EXPECT_RETURN(
          Util::is_struct_variant_registered(p_Identifier),
          "To register a property editor for a structvariant the "
          "variant "
          "identifier needs to be registered first.");

      g_StructVariantPropertyEditors[p_Identifier] = p_Fn;
    }

    Util::Optional<StructPropertyEditorFn>
    find_struct_property_editor(
        const Util::TypeIdentifier p_Identifier)
    {
      auto l_Pos = g_StructPropertyEditors.find(p_Identifier);
      if (l_Pos != g_StructPropertyEditors.end()) {
        return l_Pos->second;
      }
      return Util::EmptyOptional;
    }

    Util::Optional<StructPropertyEditorFn>
    find_struct_variant_property_editor(
        const Util::TypeIdentifier p_Identifier)
    {
      auto l_Pos = g_StructVariantPropertyEditors.find(p_Identifier);
      if (l_Pos != g_StructVariantPropertyEditors.end()) {
        return l_Pos->second;
      }
      return Util::EmptyOptional;
    }

    TypeAction TypeAction::init_delete_action(const Util::Name p_Id)
    {
      TypeAction l_Action;

      l_Action.id = p_Id;
      l_Action.label = "Delete";
      l_Action.icon = LOW_GUI_ICON_DELETE;
      l_Action.flags = TypeActionFlags::ContextMenu;
      l_Action.priority = 0;
      l_Action.surfaces =
          TypeActionSurface::AssetExplorerContextMenu |
          TypeActionSurface::AssetWidgetContextMenu;
      l_Action.is_visible =
          [](const TypeActionContext &p_Context) -> bool {
        return true;
      };
      l_Action.is_enabled =
          [](const TypeActionContext &p_Context) -> bool {
        return true;
      };
      l_Action.execute =
          [](const TypeActionContext &p_Context) -> void {
        Util::Handle l_Handle = p_Context.handle;

        if (Util::AssetManager::has_bundle(l_Handle)) {
          Util::AssetManager::delete_bundle(l_Handle);
        } else {
          Util::RTTI::TypeInfo l_TypeInfo =
              Util::Handle::get_type_info(l_Handle.get_type());
          l_TypeInfo.destroy(l_Handle);
        }
      };

      return l_Action;
    }
  } // namespace Editor
} // namespace Low
