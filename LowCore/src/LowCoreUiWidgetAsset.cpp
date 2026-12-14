#include "LowCoreUiWidgetAsset.h"

#include <algorithm>

#include "LowUtil.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilProfiler.h"
#include "LowUtilConfig.h"
#include "LowUtilHashing.h"
#include "LowUtilSerialization.h"
#include "LowUtilObserverManager.h"
#include "LowUtilAssetManager.h"

// LOW_CODEGEN:BEGIN:CUSTOM:SOURCE_CODE

#include "LowUtilAssetManager.h"
#include "LowUtilString.h"
#include "LowCoreUiDisplay.h"
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Core {
    namespace UI {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

      static bool
      resolve_binding_identity(Util::Handle p_Handle, u64 &p_LocalId,
                               uint16_t &p_ComponentTypeId)
      {
        if (!Util::Handle::is_registered_type(p_Handle.get_type())) {
          return false;
        }

        const Util::RTTI::TypeInfo &l_TypeInfo =
            Util::Handle::get_type_info(p_Handle.get_type());

        auto l_ElemPropPos = l_TypeInfo.properties.find(N(element));
        if (l_ElemPropPos == l_TypeInfo.properties.end()) {
          return false;
        }

        Element l_Element =
            *(Element *)l_ElemPropPos->second.get_return(p_Handle);
        if (!l_Element.is_alive()) {
          return false;
        }

        p_LocalId = l_Element.get_local_id();
        p_ComponentTypeId = p_Handle.get_type();
        return true;
      }

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      u16 WidgetAsset::ms_TypeId = 0;
      const Low::Util::TypeIdentifier
          WidgetAsset::IDENTIFIER(LOW_NAME(1181529166),
                                  LOW_NAME(2149613867));
      uint32_t WidgetAsset::ms_Capacity = 0u;
      uint32_t WidgetAsset::ms_PageSize = 0u;
      Low::Util::List<WidgetAsset> WidgetAsset::ms_LivingInstances;
      Low::Util::List<Low::Util::Instances::Page *>
          WidgetAsset::ms_Pages;

      Low::Util::Handle WidgetAsset::_make(Low::Util::Name p_Name)
      {
        return make(p_Name).get_id();
      }

      WidgetAsset WidgetAsset::make(Low::Util::Name p_Name)
      {
        return make(p_Name, 0ull);
      }

      WidgetAsset WidgetAsset::make(Low::Util::Name p_Name,
                                    Low::Util::UniqueId p_UniqueId)
      {
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        uint32_t l_Index = create_instance(l_PageIndex, l_SlotIndex);

        WidgetAsset l_Handle;
        l_Handle.m_Data.m_Index = l_Index;
        l_Handle.m_Data.m_Generation =
            ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
        l_Handle.m_Data.m_Type = WidgetAsset::ms_TypeId;

        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, WidgetAsset, state,
                                   Low::Core::UI::LoadState))
            Low::Core::UI::LoadState();
        new (ACCESSOR_TYPE_SOA_PTR(
            l_Handle, WidgetAsset, content,
            Low::Util::List<Low::Core::UI::ElementDescriptor>))
            Low::Util::List<Low::Core::UI::ElementDescriptor>();
        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, WidgetAsset, controller,
                                   Low::Core::UI::Controller))
            Low::Core::UI::Controller();
        ACCESSOR_TYPE_SOA(l_Handle, WidgetAsset,
                          has_custom_controller, bool) = false;
        new (ACCESSOR_TYPE_SOA_PTR(
            l_Handle, WidgetAsset, bindings,
            Low::Util::List<BindingDescription>))
            Low::Util::List<BindingDescription>();
        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, WidgetAsset,
                                   spawned_instances,
                                   Low::Util::Set<WidgetInstance>))
            Low::Util::Set<WidgetInstance>();
        ACCESSOR_TYPE_SOA(l_Handle, WidgetAsset, name,
                          Low::Util::Name) = Low::Util::Name(0u);

        l_Handle.set_name(p_Name);

        ms_LivingInstances.push_back(l_Handle);

        if (p_UniqueId > 0ull) {
          l_Handle.set_unique_id(p_UniqueId);
        } else {
          l_Handle.set_unique_id(
              Low::Util::generate_unique_id(l_Handle.get_id()));
        }
        Low::Util::register_unique_id(l_Handle.get_unique_id(),
                                      l_Handle.get_id());

        // LOW_CODEGEN:BEGIN:CUSTOM:MAKE

        l_Handle.set_state(LoadState::Unloaded);
        l_Handle.set_local_element_id_counter(1);
        // LOW_CODEGEN::END::CUSTOM:MAKE

        return l_Handle;
      }

      void WidgetAsset::destroy()
      {
        LOW_ASSERT(is_alive(), "Cannot destroy dead object");

        {
          // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY

          // LOW_CODEGEN::END::CUSTOM:DESTROY
        }

        broadcast_observable(OBSERVABLE_DESTROY);

        Low::Util::remove_unique_id(get_unique_id());

        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        _LOW_ASSERT(get_page_for_index(get_index(), l_PageIndex,
                                       l_SlotIndex));
        Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];

        l_Page->slots[l_SlotIndex].m_Occupied = false;
        l_Page->slots[l_SlotIndex].m_Generation++;

        for (auto it = ms_LivingInstances.begin();
             it != ms_LivingInstances.end();) {
          if (it->get_id() == get_id()) {
            it = ms_LivingInstances.erase(it);
          } else {
            it++;
          }
        }
      }

      void WidgetAsset::initialize()
      {
        const Low::Util::TypeIdentifier l_IdentifierNames(
            N(LowCore), N(WidgetAsset));

        // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE

        // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

        ms_Capacity = Low::Util::Config::get_capacity(N(LowCore),
                                                      N(WidgetAsset));

        ms_PageSize = Low::Math::Util::clamp(
            Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
        {
          u32 l_Capacity = 0u;
          while (l_Capacity < ms_Capacity) {
            Low::Util::Instances::Page *i_Page =
                new Low::Util::Instances::Page;
            Low::Util::Instances::initialize_page(
                i_Page, WidgetAsset::Data::get_size(), ms_PageSize);
            ms_Pages.push_back(i_Page);
            l_Capacity += ms_PageSize;
          }
          ms_Capacity = l_Capacity;
        }

        Low::Util::RTTI::TypeInfo l_TypeInfo;
        l_TypeInfo.name = N(WidgetAsset);
        l_TypeInfo.typeId = ms_TypeId;
        l_TypeInfo.get_capacity = &get_capacity;
        l_TypeInfo.is_alive = &WidgetAsset::is_alive;
        l_TypeInfo.destroy = &WidgetAsset::destroy;
        l_TypeInfo.serialize = &WidgetAsset::serialize;
        l_TypeInfo.deserialize = &WidgetAsset::deserialize;
        l_TypeInfo.find_by_index = &WidgetAsset::_find_by_index;
        l_TypeInfo.notify = &WidgetAsset::_notify;
        l_TypeInfo.post_load = nullptr;
        l_TypeInfo.find_by_name = &WidgetAsset::_find_by_name;
        l_TypeInfo.make_component = nullptr;
        l_TypeInfo.make_default = &WidgetAsset::_make;
        l_TypeInfo.duplicate_default = &WidgetAsset::_duplicate;
        l_TypeInfo.duplicate_component = nullptr;
        l_TypeInfo.get_living_instances =
            reinterpret_cast<Low::Util::RTTI::LivingInstancesGetter>(
                &WidgetAsset::living_instances);
        l_TypeInfo.get_living_count = &WidgetAsset::living_count;
        l_TypeInfo.component = false;
        l_TypeInfo.uiComponent = false;
        {
          // Property: state
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(state);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, state);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::state);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_state();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, state,
                Low::Core::UI::LoadState);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_state(*(Low::Core::UI::LoadState *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((Low::Core::UI::LoadState *)p_Data) =
                l_Handle.get_state();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: state
        }
        {
          // Property: content
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(content);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, content);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::content);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::LIST;
          l_PropertyInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_content();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, content,
                Low::Util::List<Low::Core::UI::ElementDescriptor>);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_content(
                *(Low::Util::List<Low::Core::UI::ElementDescriptor> *)
                    p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((void **)p_Data) = &l_Handle.get_content();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: content
        }
        {
          // Property: path
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(path);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, path);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::path);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::STRING;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_path();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, path, Low::Util::String);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            Low::Util::String &l_Data = *(Low::Util::String *)p_Data;
            l_Data = l_Handle.get_path();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: path
        }
        {
          // Property: data_path
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(data_path);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, data_path);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::data_path);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::STRING;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_data_path();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, data_path, Low::Util::String);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            Low::Util::String &l_Data = *(Low::Util::String *)p_Data;
            l_Data = l_Handle.get_data_path();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: data_path
        }
        {
          // Property: controller
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(controller);
          l_PropertyInfo.editorProperty = true;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, controller);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::controller);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType =
              Low::Core::UI::Controller::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_controller();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, controller,
                Low::Core::UI::Controller);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_controller(
                *(Low::Core::UI::Controller *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((Low::Core::UI::Controller *)p_Data) =
                l_Handle.get_controller();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: controller
        }
        {
          // Property: has_custom_controller
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(has_custom_controller);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, has_custom_controller);
          l_PropertyInfo.size =
              sizeof(WidgetAsset::Data::has_custom_controller);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.has_custom_controller();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, has_custom_controller, bool);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.has_custom_controller(*(bool *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((bool *)p_Data) = l_Handle.has_custom_controller();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: has_custom_controller
        }
        {
          // Property: local_element_id_counter
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(local_element_id_counter);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, local_element_id_counter);
          l_PropertyInfo.size =
              sizeof(WidgetAsset::Data::local_element_id_counter);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            return nullptr;
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {};
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: local_element_id_counter
        }
        {
          // Property: custom_controller_id
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(custom_controller_id);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, custom_controller_id);
          l_PropertyInfo.size =
              sizeof(WidgetAsset::Data::custom_controller_id);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_custom_controller_id();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, WidgetAsset,
                                              custom_controller_id,
                                              uint64_t);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_custom_controller_id(*(uint64_t *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((uint64_t *)p_Data) =
                l_Handle.get_custom_controller_id();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: custom_controller_id
        }
        {
          // Property: bindings
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(bindings);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, bindings);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::bindings);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::LIST;
          l_PropertyInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_bindings();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, bindings,
                Low::Util::List<BindingDescription>);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_bindings(
                *(Low::Util::List<BindingDescription> *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((void **)p_Data) = &l_Handle.get_bindings();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: bindings
        }
        {
          // Property: spawned_instances
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(spawned_instances);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, spawned_instances);
          l_PropertyInfo.size =
              sizeof(WidgetAsset::Data::spawned_instances);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::SET;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType = WidgetInstance::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_spawned_instances();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, WidgetAsset, spawned_instances,
                Low::Util::Set<WidgetInstance>);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((Low::Util::Set<WidgetInstance> *)p_Data) =
                l_Handle.get_spawned_instances();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: spawned_instances
        }
        {
          // Property: unique_id
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(unique_id);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, unique_id);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::unique_id);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_unique_id();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, WidgetAsset,
                                              unique_id,
                                              Low::Util::UniqueId);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((Low::Util::UniqueId *)p_Data) =
                l_Handle.get_unique_id();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: unique_id
        }
        {
          // Property: name
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(name);
          l_PropertyInfo.editorProperty = true;
          l_PropertyInfo.dataOffset =
              offsetof(WidgetAsset::Data, name);
          l_PropertyInfo.size = sizeof(WidgetAsset::Data::name);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::NAME;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.get_name();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, WidgetAsset,
                                              name, Low::Util::Name);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            WidgetAsset l_Handle = p_Handle.get_id();
            l_Handle.set_name(*(Low::Util::Name *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            WidgetAsset l_Handle = p_Handle.get_id();
            *((Low::Util::Name *)p_Data) = l_Handle.get_name();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: name
        }
        {
          // Function: get_next_local_id
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(get_next_local_id);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_FunctionInfo.handleType = 0;
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: get_next_local_id
        }
        {
          // Function: serialize_content
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(serialize_content);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Node);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: serialize_content
        }
        {
          // Function: parse_content
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(parse_content);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Node);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: parse_content
        }
        {
          // Function: parse_element
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(parse_element);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Node);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Descriptor);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: parse_element
        }
        {
          // Function: spawn_instance
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(spawn_instance);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_FunctionInfo.handleType = WidgetInstance::type_id();
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Canvas);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Renderer::UiCanvas::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: spawn_instance
        }
        {
          // Function: spawn_on_screen
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(spawn_on_screen);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_FunctionInfo.handleType = WidgetInstance::type_id();
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Screen);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::Screen::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: spawn_on_screen
        }
        {
          // Function: spawn_element
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(spawn_element);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_FunctionInfo.handleType =
              Low::Core::UI::Element::type_id();
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Instance);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::WidgetInstance::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Canvas);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Renderer::UiCanvas::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Descriptor);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Parent);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::Element::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: spawn_element
        }
        {
          // Function: spawn_from_element_descriptor
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(spawn_from_element_descriptor);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_FunctionInfo.handleType =
              Low::Core::UI::Element::type_id();
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Instance);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::WidgetInstance::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Canvas);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Renderer::UiCanvas::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Descriptor);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Parent);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::Element::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: spawn_from_element_descriptor
        }
        {
          // Function: fill_element_descriptor
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(fill_element_descriptor);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::BOOL;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Element);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::Element::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Descriptor);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Instance);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::WidgetInstance::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: fill_element_descriptor
        }
        {
          // Function: fill_content_from_instance
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(fill_content_from_instance);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Instance);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::UI::WidgetInstance::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: fill_content_from_instance
        }
        {
          // Function: serialize_element_descriptor
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(serialize_element_descriptor);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Descriptor);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Node);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: serialize_element_descriptor
        }
        {
          // Function: create_binding
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(create_binding);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_ControllerBindingOption);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_BindHandle);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_BindPropertyName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: create_binding
        }
        {
          // Function: has_binding
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(has_binding);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::BOOL;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Handle);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_BindPropertyName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: has_binding
        }
        {
          // Function: get_binding
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(get_binding);
          l_FunctionInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Handle);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_BindPropertyName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: get_binding
        }
        {
          // Function: clear_bindings
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(clear_bindings);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Handle);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_BindPropertyName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: clear_bindings
        }
        ms_TypeId = Low::Util::Handle::register_type_info(IDENTIFIER,
                                                          l_TypeInfo);

        // LOW_CODEGEN:BEGIN:CUSTOM:POSTINITIALIZE

        {
          Util::AssetManager::AssetTypeBuilder l_Builder(N(UiWidget),
                                                         IDENTIFIER);
          l_Builder.auto_initialize(true)
              .initialize_on_startup(true)
              .add_asset_suffix(".uiwidget.yaml");
          l_Builder
              .add_initialize_directory(Util::get_project().dataPath,
                                        true)
              .supports_loading(true)
              .is_loadable([](Util::Handle p_Handle) -> bool {
                WidgetAsset l_Asset = p_Handle.get_id();
                return l_Asset.is_alive() &&
                       l_Asset.get_state() == LoadState::Unloaded;
              })
              .loader([](Util::Handle p_Handle) {
                WidgetAsset l_Asset = p_Handle.get_id();

                l_Asset.set_state(LoadState::Loaded);

                Util::Serial::Node l_DataNode =
                    Util::Serial::load_yaml_file(
                        l_Asset.get_data_path().c_str());

                if (l_DataNode["local_element_id_counter"]) {
                  l_Asset.set_local_element_id_counter(
                      l_DataNode["local_element_id_counter"]
                          .as<Util::U64Id>());
                } else {
                  l_Asset.set_local_element_id_counter(1);
                }

                l_Asset.get_content().clear();
                if (l_DataNode["content"]) {
                  l_Asset.parse_content(l_DataNode["content"]);
                }

                if (l_DataNode["controller"]) {
                  if (l_DataNode["custom_controller"]) {
                    l_Asset.has_custom_controller(
                        l_DataNode["custom_controller"].as<bool>());

                    if (l_DataNode["custom_controller_id"]) {
                      l_Asset.set_custom_controller_id(
                          l_DataNode["custom_controller_id"]
                              .as<Util::U64Id>());
                    }
                  }
                  Util::Name l_ControllerName =
                      l_DataNode["controller"].as<Util::Name>();
                  Controller l_Controller =
                      Controller::find_by_name(l_ControllerName);
                  if (l_Controller.is_alive()) {
                    l_Asset.set_controller(l_Controller);
                  } else {
                    Util::resolve_handle_reference_by_name(
                        l_Asset.get_id(), N(controller),
                        l_ControllerName);
                  }
                }

                if (l_DataNode["bindings"]) {
                  if (!l_Asset.get_controller().is_alive()) {
                    LOW_LOG_WARN
                        << "Widget asset '" << l_Asset.get_name()
                        << "' contains binding information but a "
                           "controller could not be loaded for it."
                        << LOW_LOG_END;
                  } else {
                    Util::List<BindingOption> l_Options;
                    l_Asset.get_controller().fill_binding_options(
                        l_Options);
                    for (auto it = l_DataNode["bindings"].begin();
                         it != l_DataNode["bindings"].end(); ++it) {
                      Util::Serial::Node &i_Node = (*it).value;

                      BindingDescription i_Binding;
                      i_Binding.local_id =
                          i_Node["local_id"].as<Util::U64Id>();
                      i_Binding.propertyName =
                          i_Node["property_name"].as<Util::Name>();
                      i_Binding.memberName =
                          i_Node["member_name"].as<Util::Name>();
                      i_Binding.componentType =
                          i_Node["component_type"]
                              .as<Util::TypeIdentifier>();

                      bool i_BindingFound = false;
                      for (const BindingOption &i_Option :
                           l_Options) {
                        if (i_Option.name == i_Binding.memberName) {
                          i_BindingFound = true;
                          i_Binding.type = i_Option.type;
                          break;
                        }
                      }

                      if (i_BindingFound) {
                        l_Asset.get_bindings().push_back(i_Binding);
                      } else {
                        LOW_LOG_WARN
                            << "Failed to load binding '"
                            << i_Binding.propertyName << " -> "
                            << i_Binding.memberName
                            << "' for the UI widget "
                            << l_Asset.get_name()
                            << " because the member could not "
                               "be found on the controller."
                            << LOW_LOG_END;
                      }
                    }
                  }
                }
              });
          l_Builder
              .initializer([](const Util::String &p_Path)
                               -> Util::Handle {
                const Util::String l_FileName =
                    Util::PathHelper::get_base_name_no_ext(p_Path);

                Util::Serial::Node l_Node =
                    Util::Serial::load_yaml_file(p_Path.c_str());

                if (l_Node["unique_id"]) {
                  const u64 l_UniqueId =
                      l_Node["unique_id"].as<Util::U64Id>();
                  Util::Handle l_Found =
                      Util::find_handle_by_unique_id(l_UniqueId);
                  WidgetAsset l_W = l_Found.get_id();
                  if (l_W.is_alive()) {
                    return Util::Handle::DEAD;
                  }
                }

                WidgetAsset l_Asset = WidgetAsset::deserialize(
                    l_Node, Util::Handle::DEAD);
                l_Asset.set_path(p_Path);
                const Util::String l_DataFileName =
                    Util::hash_to_string(l_Asset.get_unique_id()) +
                    ".uiwidgetdata.yaml";
                const Util::String l_DataPath =
                    Util::project_asset_cache_path(l_DataFileName);
                l_Asset.set_data_path(l_DataPath);

                Util::AssetManager::register_bundle(
                    Util::AssetManager::BundleBuilder(
                        l_Asset.get_id())
                        .file(l_Asset.get_path(), N(discovery),
                              Util::AssetManager::OnMissingPolicy::
                                  DeleteBundle)
                        .file(l_Asset.get_data_path(), N(payload),
                              Util::AssetManager::OnMissingPolicy::
                                  DeleteBundle)
                        .build());

                return l_Asset.get_id();
              })
              .creatable()
              .creator([](const Util::Name p_Name,
                          const Util::String &p_Path)
                           -> Util::Handle {
                WidgetAsset l_Asset = WidgetAsset::make(p_Name);
                l_Asset.set_path(p_Path);

                const Util::String l_DataFileName =
                    Util::hash_to_string(l_Asset.get_unique_id()) +
                    ".uiwidgetdata.yaml";
                const Util::String l_DataPath =
                    Util::project_asset_cache_path(l_DataFileName);

                l_Asset.set_data_path(l_DataPath);

                Util::AssetManager::register_bundle(
                    Util::AssetManager::BundleBuilder(
                        l_Asset.get_id())
                        .file(l_Asset.get_path(), N(discovery),
                              Util::AssetManager::OnMissingPolicy::
                                  DeleteBundle)
                        .file(l_Asset.get_data_path(), N(payload),
                              Util::AssetManager::OnMissingPolicy::
                                  DeleteBundle)
                        .build());

                return l_Asset.get_id();
              })
              .supports_saving(true)
              .saver([](Util::Handle p_Handle) {
                WidgetAsset l_Asset = p_Handle.get_id();

                Util::Serial::Node l_ResourceNode;
                l_Asset.serialize(l_ResourceNode);
                Util::Serial::write_yaml_file(
                    l_Asset.get_path().c_str(), l_ResourceNode);

                Util::Serial::Node l_DataNode;
                l_Asset.serialize_content(l_DataNode);

                Util::Serial::write_yaml_file(
                    l_Asset.get_data_path().c_str(), l_DataNode);
              });

          Util::AssetManager::register_asset_type(l_Builder.build());

          Util::AssetManager::register_owned_lost_handler(
              ms_TypeId,
              [](Util::Handle p_Owner, Util::Handle p_Lost) {
                WidgetAsset l_Asset = p_Owner.get_id();
                if (!l_Asset.is_alive()) {
                  return;
                }

                Controller l_NoController = Util::Handle::DEAD;
                l_Asset.set_controller(l_NoController);
                l_Asset.has_custom_controller(false);
                l_Asset.set_custom_controller_id(0ull);
              });
        }
        // LOW_CODEGEN::END::CUSTOM:POSTINITIALIZE
      }

      void WidgetAsset::cleanup()
      {
        Low::Util::List<WidgetAsset> l_Instances = ms_LivingInstances;
        for (uint32_t i = 0u; i < l_Instances.size(); ++i) {
          l_Instances[i].destroy();
        }
        for (auto it = ms_Pages.begin(); it != ms_Pages.end();) {
          Low::Util::Instances::Page *i_Page = *it;
          free(i_Page->buffer);
          free(i_Page->slots);
          delete i_Page;
          it = ms_Pages.erase(it);
        }

        ms_Capacity = 0;
      }

      Low::Util::Handle WidgetAsset::_find_by_index(uint32_t p_Index)
      {
        return find_by_index(p_Index).get_id();
      }

      WidgetAsset WidgetAsset::find_by_index(uint32_t p_Index)
      {
        LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

        WidgetAsset l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Type = WidgetAsset::ms_TypeId;

        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        if (!get_page_for_index(p_Index, l_PageIndex, l_SlotIndex)) {
          l_Handle.m_Data.m_Generation = 0;
        }
        Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
        l_Handle.m_Data.m_Generation =
            l_Page->slots[l_SlotIndex].m_Generation;

        return l_Handle;
      }

      WidgetAsset WidgetAsset::create_handle_by_index(u32 p_Index)
      {
        if (p_Index < get_capacity()) {
          return find_by_index(p_Index);
        }

        WidgetAsset l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Generation = 0;
        l_Handle.m_Data.m_Type = WidgetAsset::ms_TypeId;

        return l_Handle;
      }

      bool WidgetAsset::is_alive() const
      {
        if (m_Data.m_Type != WidgetAsset::ms_TypeId) {
          return false;
        }
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        if (!get_page_for_index(get_index(), l_PageIndex,
                                l_SlotIndex)) {
          return false;
        }
        Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
        return m_Data.m_Type == WidgetAsset::ms_TypeId &&
               l_Page->slots[l_SlotIndex].m_Occupied &&
               l_Page->slots[l_SlotIndex].m_Generation ==
                   m_Data.m_Generation;
      }

      uint32_t WidgetAsset::get_capacity()
      {
        return ms_Capacity;
      }

      Low::Util::Handle
      WidgetAsset::_find_by_name(Low::Util::Name p_Name)
      {
        return find_by_name(p_Name).get_id();
      }

      WidgetAsset WidgetAsset::find_by_name(Low::Util::Name p_Name)
      {

        // LOW_CODEGEN:BEGIN:CUSTOM:FIND_BY_NAME

        // LOW_CODEGEN::END::CUSTOM:FIND_BY_NAME

        for (auto it = ms_LivingInstances.begin();
             it != ms_LivingInstances.end(); ++it) {
          if (it->get_name() == p_Name) {
            return *it;
          }
        }
        return Low::Util::Handle::DEAD;
      }

      WidgetAsset WidgetAsset::duplicate(Low::Util::Name p_Name) const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE

        LOW_ASSERT_WARN(false, "Not implemented");
        return 0;
        // LOW_CODEGEN::END::CUSTOM:DUPLICATE
      }

      WidgetAsset WidgetAsset::duplicate(WidgetAsset p_Handle,
                                         Low::Util::Name p_Name)
      {
        return p_Handle.duplicate(p_Name);
      }

      Low::Util::Handle
      WidgetAsset::_duplicate(Low::Util::Handle p_Handle,
                              Low::Util::Name p_Name)
      {
        WidgetAsset l_WidgetAsset = p_Handle.get_id();
        return l_WidgetAsset.duplicate(p_Name);
      }

      void
      WidgetAsset::serialize(Low::Util::Serial::Node &p_Node) const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER
        p_Node["name"] = get_name();
        p_Node["unique_id"] = Util::U64Id{get_unique_id()};
        // LOW_CODEGEN::END::CUSTOM:SERIALIZER
      }

      void WidgetAsset::serialize(Low::Util::Handle p_Handle,
                                  Low::Util::Serial::Node &p_Node)
      {
        WidgetAsset l_WidgetAsset = p_Handle.get_id();
        l_WidgetAsset.serialize(p_Node);
      }

      Low::Util::Handle
      WidgetAsset::deserialize(Low::Util::Serial::Node &p_Node,
                               Low::Util::Handle p_Creator)
      {

        // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER
        Low::Util::UniqueId l_HandleUniqueId = 0ull;
        if (p_Node["unique_id"]) {
          l_HandleUniqueId = p_Node["unique_id"].as<Util::U64Id>();
        }

        WidgetAsset l_Handle =
            WidgetAsset::make(N(WidgetAsset), l_HandleUniqueId);

        if (p_Node["path"]) {
          l_Handle.set_path(p_Node["path"].as<Low::Util::String>());
        }
        if (p_Node["name"]) {
          l_Handle.set_name(p_Node["name"].as<Low::Util::Name>());
        }

        return l_Handle;
        // LOW_CODEGEN::END::CUSTOM:DESERIALIZER
      }

      void WidgetAsset::broadcast_observable(
          Low::Util::Name p_Observable) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        Low::Util::notify(l_Key);
      }

      u64
      WidgetAsset::observe(Low::Util::Name p_Observable,
                           Low::Util::Function<void(Low::Util::Handle,
                                                    Low::Util::Name)>
                               p_Observer) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        return Low::Util::observe(l_Key, p_Observer);
      }

      u64 WidgetAsset::observe(Low::Util::Name p_Observable,
                               Low::Util::Handle p_Observer) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        return Low::Util::observe(l_Key, p_Observer);
      }

      void WidgetAsset::notify(Low::Util::Handle p_Observed,
                               Low::Util::Name p_Observable)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY

        // LOW_CODEGEN::END::CUSTOM:NOTIFY
      }

      void WidgetAsset::_notify(Low::Util::Handle p_Observer,
                                Low::Util::Handle p_Observed,
                                Low::Util::Name p_Observable)
      {
        WidgetAsset l_WidgetAsset = p_Observer.get_id();
        l_WidgetAsset.notify(p_Observed, p_Observable);
      }

      Low::Core::UI::LoadState WidgetAsset::get_state() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_state

        // LOW_CODEGEN::END::CUSTOM:GETTER_state

        return TYPE_SOA(WidgetAsset, state, Low::Core::UI::LoadState);
      }
      void WidgetAsset::set_state(Low::Core::UI::LoadState p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_state

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_state

        // Set new value
        TYPE_SOA(WidgetAsset, state, Low::Core::UI::LoadState) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_state

        // LOW_CODEGEN::END::CUSTOM:SETTER_state

        broadcast_observable(N(state));
      }

      Low::Util::List<Low::Core::UI::ElementDescriptor> &
      WidgetAsset::get_content() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_content

        // LOW_CODEGEN::END::CUSTOM:GETTER_content

        return TYPE_SOA(
            WidgetAsset, content,
            Low::Util::List<Low::Core::UI::ElementDescriptor>);
      }
      void WidgetAsset::set_content(
          Low::Util::List<Low::Core::UI::ElementDescriptor> &p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_content

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_content

        // Set new value
        TYPE_SOA(WidgetAsset, content,
                 Low::Util::List<Low::Core::UI::ElementDescriptor>) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_content

        // LOW_CODEGEN::END::CUSTOM:SETTER_content

        broadcast_observable(N(content));
      }

      Low::Util::String WidgetAsset::get_path() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_path

        // LOW_CODEGEN::END::CUSTOM:GETTER_path

        return TYPE_SOA(WidgetAsset, path, Low::Util::String);
      }
      void WidgetAsset::set_path(const char *p_Value)
      {
        Low::Util::String l_Val(p_Value);
        set_path(l_Val);
      }

      void WidgetAsset::set_path(Low::Util::String p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_path

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_path

        // Set new value
        TYPE_SOA(WidgetAsset, path, Low::Util::String) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_path

        // LOW_CODEGEN::END::CUSTOM:SETTER_path

        broadcast_observable(N(path));
      }

      Low::Util::String WidgetAsset::get_data_path() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_data_path
        // LOW_CODEGEN::END::CUSTOM:GETTER_data_path

        return TYPE_SOA(WidgetAsset, data_path, Low::Util::String);
      }
      void WidgetAsset::set_data_path(const char *p_Value)
      {
        Low::Util::String l_Val(p_Value);
        set_data_path(l_Val);
      }

      void WidgetAsset::set_data_path(Low::Util::String p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_data_path
        // LOW_CODEGEN::END::CUSTOM:PRESETTER_data_path

        // Set new value
        TYPE_SOA(WidgetAsset, data_path, Low::Util::String) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_data_path
        // LOW_CODEGEN::END::CUSTOM:SETTER_data_path

        broadcast_observable(N(data_path));
      }

      Low::Core::UI::Controller WidgetAsset::get_controller() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_controller

        // LOW_CODEGEN::END::CUSTOM:GETTER_controller

        return TYPE_SOA(WidgetAsset, controller,
                        Low::Core::UI::Controller);
      }
      void
      WidgetAsset::set_controller(Low::Core::UI::Controller p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_controller

        if (p_Value == get_controller()) {
          return;
        }

        const bool l_OldControllerAlive = get_controller().is_alive();

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_controller

        // Set new value
        TYPE_SOA(WidgetAsset, controller, Low::Core::UI::Controller) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_controller

        for (auto it = get_spawned_instances().begin();
             it != get_spawned_instances().end();) {
          WidgetInstance i_Instance = *it;
          if (!i_Instance.is_alive()) {
            it = get_spawned_instances().erase(it);
            continue;
          }

          if (l_OldControllerAlive) {
            if (i_Instance.get_controller_instance().is_alive()) {
              i_Instance.get_controller_instance().destroy();
            }
          }

          if (p_Value.is_alive()) {
            i_Instance.set_controller_instance(
                p_Value.spawn_instance());
          }

          ++it;
        }
        // LOW_CODEGEN::END::CUSTOM:SETTER_controller

        broadcast_observable(N(controller));
      }

      bool WidgetAsset::has_custom_controller() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_has_custom_controller

        // LOW_CODEGEN::END::CUSTOM:GETTER_has_custom_controller

        return TYPE_SOA(WidgetAsset, has_custom_controller, bool);
      }
      void WidgetAsset::toggle_has_custom_controller()
      {
        has_custom_controller(!has_custom_controller());
      }

      void WidgetAsset::has_custom_controller(bool p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_has_custom_controller

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_has_custom_controller

        // Set new value
        TYPE_SOA(WidgetAsset, has_custom_controller, bool) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_has_custom_controller

        // LOW_CODEGEN::END::CUSTOM:SETTER_has_custom_controller

        broadcast_observable(N(has_custom_controller));
      }

      uint64_t WidgetAsset::get_local_element_id_counter() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_local_element_id_counter

        // LOW_CODEGEN::END::CUSTOM:GETTER_local_element_id_counter

        return TYPE_SOA(WidgetAsset, local_element_id_counter,
                        uint64_t);
      }
      void WidgetAsset::set_local_element_id_counter(uint64_t p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_local_element_id_counter

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_local_element_id_counter

        // Set new value
        TYPE_SOA(WidgetAsset, local_element_id_counter, uint64_t) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_local_element_id_counter

        // LOW_CODEGEN::END::CUSTOM:SETTER_local_element_id_counter

        broadcast_observable(N(local_element_id_counter));
      }

      uint64_t WidgetAsset::get_custom_controller_id() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_custom_controller_id

        // LOW_CODEGEN::END::CUSTOM:GETTER_custom_controller_id

        return TYPE_SOA(WidgetAsset, custom_controller_id, uint64_t);
      }
      void WidgetAsset::set_custom_controller_id(uint64_t p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_custom_controller_id

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_custom_controller_id

        // Set new value
        TYPE_SOA(WidgetAsset, custom_controller_id, uint64_t) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_custom_controller_id

        // LOW_CODEGEN::END::CUSTOM:SETTER_custom_controller_id

        broadcast_observable(N(custom_controller_id));
      }

      Low::Util::List<BindingDescription> &
      WidgetAsset::get_bindings() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_bindings
        // LOW_CODEGEN::END::CUSTOM:GETTER_bindings

        return TYPE_SOA(WidgetAsset, bindings,
                        Low::Util::List<BindingDescription>);
      }
      void WidgetAsset::set_bindings(
          Low::Util::List<BindingDescription> &p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_bindings
        // LOW_CODEGEN::END::CUSTOM:PRESETTER_bindings

        // Set new value
        TYPE_SOA(WidgetAsset, bindings,
                 Low::Util::List<BindingDescription>) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_bindings
        // LOW_CODEGEN::END::CUSTOM:SETTER_bindings

        broadcast_observable(N(bindings));
      }

      Low::Util::Set<WidgetInstance> &
      WidgetAsset::get_spawned_instances() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_spawned_instances
        // LOW_CODEGEN::END::CUSTOM:GETTER_spawned_instances

        return TYPE_SOA(WidgetAsset, spawned_instances,
                        Low::Util::Set<WidgetInstance>);
      }

      Low::Util::UniqueId WidgetAsset::get_unique_id() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_unique_id
        // LOW_CODEGEN::END::CUSTOM:GETTER_unique_id

        return TYPE_SOA(WidgetAsset, unique_id, Low::Util::UniqueId);
      }
      void WidgetAsset::set_unique_id(Low::Util::UniqueId p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_unique_id
        // LOW_CODEGEN::END::CUSTOM:PRESETTER_unique_id

        // Set new value
        TYPE_SOA(WidgetAsset, unique_id, Low::Util::UniqueId) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_unique_id
        // LOW_CODEGEN::END::CUSTOM:SETTER_unique_id

        broadcast_observable(N(unique_id));
      }

      Low::Util::Name WidgetAsset::get_name() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_name

        // LOW_CODEGEN::END::CUSTOM:GETTER_name

        return TYPE_SOA(WidgetAsset, name, Low::Util::Name);
      }
      void WidgetAsset::set_name(Low::Util::Name p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_name

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_name

        // Set new value
        TYPE_SOA(WidgetAsset, name, Low::Util::Name) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_name

        // LOW_CODEGEN::END::CUSTOM:SETTER_name

        broadcast_observable(N(name));
      }

      uint64_t WidgetAsset::get_next_local_id()
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_next_local_id

        u64 l_Id = 0;
        do {
          l_Id = get_local_element_id_counter();
          set_local_element_id_counter(
              get_local_element_id_counter() + 1);
        } while (l_Id == 0);

        return l_Id;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_next_local_id
      }

      void
      WidgetAsset::serialize_content(Low::Util::Serial::Node &p_Node)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_serialize_content
        Util::Serial::Node &l_ContentNode =
            p_Node["content"]["elements"];
        for (ElementDescriptor &i_Element : get_content()) {
          Util::Serial::Node i_ElementNode;
          serialize_element_descriptor(i_Element, i_ElementNode);

          l_ContentNode.push_back(i_ElementNode);
        }

        for (const BindingDescription &i_Binding : get_bindings()) {
          Util::Serial::Node i_BindingNode;
          i_BindingNode["local_id"] = (Util::U64Id)i_Binding.local_id;
          i_BindingNode["property_name"] = i_Binding.propertyName;
          i_BindingNode["member_name"] = i_Binding.memberName;
          i_BindingNode["component_type"] = i_Binding.componentType;

          p_Node["bindings"].push_back(i_BindingNode);
        }

        if (get_controller().is_alive()) {
          p_Node["controller"] = get_controller().get_name();
          p_Node["custom_controller"] = has_custom_controller();
          if (has_custom_controller()) {
            p_Node["custom_controller_id"] =
                Util::U64Id{get_custom_controller_id()};
          }
        }

        p_Node["local_element_id_counter"] =
            Util::U64Id{get_local_element_id_counter()};
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_serialize_content
      }

      void WidgetAsset::parse_content(Low::Util::Serial::Node &p_Node)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_parse_content

        Util::Serial::Node &l_ElementsNode = p_Node["elements"];
        if (l_ElementsNode) {
          for (u32 i = 0; i < l_ElementsNode.size(); ++i) {
            ElementDescriptor i_Descriptor;
            parse_element(l_ElementsNode[i], i_Descriptor);

            get_content().push_back(i_Descriptor);
          }
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_parse_content
      }

      void WidgetAsset::parse_element(
          Low::Util::Serial::Node &p_Node,
          Low::Core::UI::ElementDescriptor &p_Descriptor)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_parse_element

        p_Descriptor.name = p_Node["name"].as<Util::Name>();
        p_Descriptor.local_id = p_Node["local_id"].as<Util::U64Id>();

        if (p_Node["clickthrough"]) {
          p_Descriptor.clickthrough =
              p_Node["clickthrough"].as<bool>();
        }

        if (p_Node["widget_reference"]) {
          const u64 l_WidgetUniqueId =
              p_Node["widget_reference"].as<Util::U64Id>();
          p_Descriptor.widget_reference =
              Util::find_handle_by_unique_id(l_WidgetUniqueId);
          p_Descriptor.widget_offset = Math::Vector2(0);
          if (p_Node["widget_offset"]) {
            p_Descriptor.widget_offset =
                p_Node["widget_offset"].as<Math::Vector2>();
          }
        } else {
          Util::Serial::Node &l_ComponentsNode = p_Node["components"];
          if (l_ComponentsNode) {
            for (u32 i = 0; i < l_ComponentsNode.size(); ++i) {
              ComponentDescriptor i_Descriptor;
              i_Descriptor.typeId = Util::Handle::type_id(
                  Util::TypeIdentifier::from_string(
                      l_ComponentsNode[i]["type"]
                          .as<Util::String>()));
              i_Descriptor.data = l_ComponentsNode[i]["data"];

              p_Descriptor.components.push_back(i_Descriptor);
            }
          }
        }

        Util::Serial::Node &l_ChildrenNode = p_Node["children"];
        if (l_ChildrenNode) {
          for (u32 i = 0; i < l_ChildrenNode.size(); ++i) {
            ElementDescriptor i_Descriptor;
            parse_element(l_ChildrenNode[i], i_Descriptor);

            p_Descriptor.children.push_back(i_Descriptor);
          }
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_parse_element
      }

      WidgetInstance
      WidgetAsset::spawn_instance(Low::Renderer::UiCanvas p_Canvas)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_spawn_instance

        WidgetInstance l_Instance = WidgetInstance::make(get_name());
        l_Instance.set_asset(get_id());

        if (get_controller().is_alive()) {
          l_Instance.set_controller_instance(
              get_controller().spawn_instance());
        }

        Element l_RootElement = Element::make(N(root), p_Canvas);
        l_RootElement.set_widget_instance(l_Instance);
        Component::Display l_RootDisplay =
            Component::Display::make(l_RootElement);
        l_RootDisplay.pixel_scale(100, 100);
        l_RootElement.set_click_passthrough(true);

        l_Instance.set_root(l_RootElement);

        for (ElementDescriptor &i_ElementDescriptor : get_content()) {
          Element i_Element =
              spawn_element(l_Instance, p_Canvas, i_ElementDescriptor,
                            l_RootElement);
        }

        get_spawned_instances().insert(l_Instance);

        return l_Instance;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_spawn_instance
      }

      WidgetInstance
      WidgetAsset::spawn_on_screen(Low::Core::UI::Screen p_Screen)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_spawn_on_screen
        WidgetInstance l_Instance =
            spawn_instance(p_Screen.get_canvas());

        l_Instance.get_root().update_screen(p_Screen);

        return l_Instance;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_spawn_on_screen
      }

      Low::Core::UI::Element WidgetAsset::spawn_element(
          Low::Core::UI::WidgetInstance p_Instance,
          Low::Renderer::UiCanvas p_Canvas,
          Low::Core::UI::ElementDescriptor &p_Descriptor,
          Low::Core::UI::Element p_Parent)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_spawn_element

        const bool l_IsWidget =
            p_Descriptor.widget_reference.is_alive();

        Element l_Element = spawn_from_element_descriptor(
            p_Instance, p_Canvas, p_Descriptor, p_Parent);

        for (ElementDescriptor &i_Descriptor :
             p_Descriptor.children) {
          spawn_element(p_Instance, p_Canvas, i_Descriptor,
                        l_Element);
        }

        return l_Element;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_spawn_element
      }

      Low::Core::UI::Element
      WidgetAsset::spawn_from_element_descriptor(
          Low::Core::UI::WidgetInstance p_Instance,
          Low::Renderer::UiCanvas p_Canvas,
          Low::Core::UI::ElementDescriptor &p_Descriptor,
          Low::Core::UI::Element p_Parent)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_spawn_from_element_descriptor
        if (p_Descriptor.widget_reference.is_alive()) {
          Util::AssetManager::load_sync(
              p_Descriptor.widget_reference);
          WidgetInstance l_Instance =
              p_Descriptor.widget_reference.spawn_instance(p_Canvas);
          Component::Display l_Display =
              l_Instance.get_root().get_display();
          l_Display.set_parent(p_Parent.get_display());

          l_Display.pixel_position(p_Descriptor.widget_offset);

          p_Instance.get_widgets().push_back(l_Instance);

          return l_Instance.get_root();
        } else {
          Element l_Element =
              Element::make(p_Descriptor.name, p_Canvas);
          l_Element.set_local_id(p_Descriptor.local_id);
          l_Element.set_widget_instance(p_Instance.get_id());

          l_Element.set_click_passthrough(p_Descriptor.clickthrough);

          for (ComponentDescriptor &i_ComponentDescriptor :
               p_Descriptor.components) {
            Util::RTTI::TypeInfo &i_ComponentType =
                Handle::get_type_info(i_ComponentDescriptor.typeId);

            Util::Handle i_Component = i_ComponentType.deserialize(
                i_ComponentDescriptor.data, l_Element);

            if (i_Component.get_type() ==
                Component::Display::type_id()) {
              Component::Display i_Display = i_Component;
              i_Display.set_parent(p_Parent.get_display().get_id());
            }
          }

          p_Instance.get_elements().push_back(l_Element);
          p_Instance.get_element_map()[p_Descriptor.local_id] =
              l_Element;

          return l_Element;
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_spawn_from_element_descriptor
      }

      bool WidgetAsset::fill_element_descriptor(
          Low::Core::UI::Element p_Element,
          Low::Core::UI::ElementDescriptor &p_Descriptor,
          Low::Core::UI::WidgetInstance p_Instance)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_fill_element_descriptor
        WidgetInstance l_Instance = p_Element.get_widget_instance();

        Component::Display l_Display = p_Element.get_display();
        p_Descriptor.name = p_Element.get_name();
        p_Descriptor.local_id = p_Element.get_local_id();
        p_Descriptor.widget_reference = Util::Handle::DEAD;
        p_Descriptor.clickthrough = p_Element.is_click_passthrough();

        bool l_AddToHierarchy = true;

        if (p_Descriptor.local_id == 0) {
          p_Descriptor.local_id = get_next_local_id();
        }

        const bool l_IsMainWidget =
            p_Element.get_widget_instance() == p_Instance.get_id();
        const bool l_IsRoot = l_Instance.get_root() == p_Element;

        if (!l_IsMainWidget) {
          if (!l_IsRoot) {
            l_AddToHierarchy = false;
          } else {
            p_Descriptor.widget_offset =
                p_Element.get_display().pixel_position();
          }
          WidgetAsset l_Asset = l_Instance.get_asset();
          if (l_Asset.is_alive()) {
            p_Descriptor.widget_reference = l_Asset;
          }
        } else {
          for (auto &i_ComponentEntry : p_Element.get_components()) {
            Util::Handle i_Component = i_ComponentEntry.second;
            Util::RTTI::TypeInfo &i_ComponentType =
                Util::Handle::get_type_info(i_ComponentEntry.first);

            ComponentDescriptor i_ComponentDescriptor;
            i_ComponentDescriptor.typeId = i_Component.get_type();
            i_ComponentType.serialize(i_Component,
                                      i_ComponentDescriptor.data);

            i_ComponentDescriptor.data.remove("_unique_id");
            i_ComponentDescriptor.data.remove("unique_id");

            p_Descriptor.components.push_back(i_ComponentDescriptor);
          }
        }

        for (Component::Display i_Display :
             l_Display.get_children()) {
          Element i_Element = i_Display.get_element();
          ElementDescriptor i_ElementDescriptor;
          const bool i_Add = fill_element_descriptor(
              i_Element, i_ElementDescriptor, p_Instance);

          if (i_Add) {
            p_Descriptor.children.push_back(i_ElementDescriptor);
          }
        }
        return l_AddToHierarchy;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_fill_element_descriptor
      }

      void WidgetAsset::fill_content_from_instance(
          Low::Core::UI::WidgetInstance p_Instance)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_fill_content_from_instance

        get_content().clear();

        Component::Display l_RootDisplay =
            p_Instance.get_root().get_display();

        for (Component::Display i_Display :
             l_RootDisplay.get_children()) {
          Element i_Element = i_Display.get_element();
          ElementDescriptor i_Descriptor;

          const bool i_Add = fill_element_descriptor(
              i_Element, i_Descriptor, p_Instance);
          if (i_Add) {
            get_content().push_back(i_Descriptor);
          }
        }

        // LOW_CODEGEN::END::CUSTOM:FUNCTION_fill_content_from_instance
      }

      void WidgetAsset::serialize_element_descriptor(
          const Low::Core::UI::ElementDescriptor &p_Descriptor,
          Low::Util::Serial::Node &p_Node) const
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_serialize_element_descriptor

        p_Node["name"] = p_Descriptor.name;
        p_Node["local_id"] = Util::U64Id{p_Descriptor.local_id};
        p_Node["clickthrough"] = p_Descriptor.clickthrough;

        if (p_Descriptor.widget_reference.is_alive()) {
          p_Node["widget_reference"] = Util::U64Id{
              p_Descriptor.widget_reference.get_unique_id()};
          p_Node["widget_offset"] = p_Descriptor.widget_offset;
        } else {
          Util::Serial::Node &i_ComponentsNode = p_Node["components"];
          for (const ComponentDescriptor &i_Component :
               p_Descriptor.components) {
            Util::Serial::Node i_ComponentNode;
            i_ComponentNode["type"] =
                Util::Handle::identifier(i_Component.typeId);
            i_ComponentNode["data"] = i_Component.data;
            if (i_ComponentNode["data"]["_unique_id"]) {
              i_ComponentNode["data"].remove("_unique_id");
            }

            i_ComponentsNode.push_back(i_ComponentNode);
          }
        }
        if (!p_Descriptor.children.empty()) {
          Util::Serial::Node &l_ChildrenNode = p_Node["children"];
          for (const ElementDescriptor &i_Element :
               p_Descriptor.children) {
            Util::Serial::Node i_ElementNode;
            serialize_element_descriptor(i_Element, i_ElementNode);
            l_ChildrenNode.push_back(i_ElementNode);
          }
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_serialize_element_descriptor
      }

      void WidgetAsset::create_binding(
          Util::Name p_ControllerBindingOption,
          Util::Handle p_BindHandle, Util::Name p_BindPropertyName)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_create_binding
        Controller l_Controller = get_controller();
        if (!l_Controller.is_alive()) {
          LOW_LOG_WARN << "Cannot create binding: widget asset '"
                       << get_name().c_str()
                       << "' has no alive controller." << LOW_LOG_END;
          return;
        }

        Util::List<BindingOption> l_Options;
        l_Controller.fill_binding_options(l_Options);

        BindingOption l_Option;

        bool l_OptionFound = false;
        for (const BindingOption &i_Option : l_Options) {
          if (i_Option.name == p_ControllerBindingOption) {
            l_OptionFound = true;
            l_Option = i_Option;
            break;
          }
        }
        if (!l_OptionFound) {
          LOW_LOG_WARN
              << "Cannot create binding: '"
              << p_ControllerBindingOption.c_str()
              << "' is not a bindable variable on this widget's "
                 "controller."
              << LOW_LOG_END;
          return;
        }

        if (!Util::Handle::is_registered_type(
                p_BindHandle.get_type())) {
          LOW_LOG_WARN << "Cannot create binding: target handle is "
                          "not a registered type."
                       << LOW_LOG_END;
          return;
        }

        const Util::RTTI::TypeInfo &l_TypeInfo =
            Util::Handle::get_type_info(p_BindHandle.get_type());

        auto l_PropPos =
            l_TypeInfo.properties.find(p_BindPropertyName);
        if (l_PropPos == l_TypeInfo.properties.end()) {
          LOW_LOG_WARN << "Cannot create binding: property '"
                       << p_BindPropertyName.c_str()
                       << "' does not exist on the target handle."
                       << LOW_LOG_END;
          return;
        }

        auto l_ElemPropPos = l_TypeInfo.properties.find(N(element));
        if (l_ElemPropPos == l_TypeInfo.properties.end()) {
          LOW_LOG_WARN << "Cannot create binding: target handle is "
                          "not a ui component."
                       << LOW_LOG_END;
          return;
        }

        Element l_Element =
            *(Element *)l_ElemPropPos->second.get_return(
                p_BindHandle);
        if (!l_Element.is_alive()) {
          LOW_LOG_WARN << "Cannot create binding: target handle's "
                          "element is dead."
                       << LOW_LOG_END;
          return;
        }

        clear_bindings(p_BindHandle, p_BindPropertyName);

        BindingDescription l_Binding;
        l_Binding.memberName = p_ControllerBindingOption;
        l_Binding.type = l_Option.type;
        l_Binding.local_id = l_Element.get_local_id();
        l_Binding.componentType =
            Util::Handle::identifier(p_BindHandle.get_type());
        l_Binding.propertyName = p_BindPropertyName;

        get_bindings().push_back(l_Binding);
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_create_binding
      }

      bool WidgetAsset::has_binding(Util::Handle p_Handle,
                                    Util::Name p_BindPropertyName)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_has_binding
        u64 l_LocalId;
        uint16_t l_ComponentTypeId;
        if (!resolve_binding_identity(p_Handle, l_LocalId,
                                      l_ComponentTypeId)) {
          return false;
        }

        for (const BindingDescription &i_Binding : get_bindings()) {
          if (i_Binding.local_id == l_LocalId &&
              Util::Handle::type_id(i_Binding.componentType) ==
                  l_ComponentTypeId &&
              i_Binding.propertyName == p_BindPropertyName) {
            return true;
          }
        }
        return false;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_has_binding
      }

      BindingDescription &
      WidgetAsset::get_binding(Util::Handle p_Handle,
                               Util::Name p_BindPropertyName)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_binding
        u64 l_LocalId;
        uint16_t l_ComponentTypeId;
        _LOW_ASSERT(resolve_binding_identity(p_Handle, l_LocalId,
                                             l_ComponentTypeId));

        for (BindingDescription &i_Binding : get_bindings()) {
          if (i_Binding.local_id == l_LocalId &&
              Util::Handle::type_id(i_Binding.componentType) ==
                  l_ComponentTypeId &&
              i_Binding.propertyName == p_BindPropertyName) {
            return i_Binding;
          }
        }
        _LOW_ASSERT(false);
        return get_bindings()[0];
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_binding
      }

      void WidgetAsset::clear_bindings(Util::Handle p_Handle,
                                       Util::Name p_BindPropertyName)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_clear_bindings
        u64 l_LocalId;
        uint16_t l_ComponentTypeId;
        if (!resolve_binding_identity(p_Handle, l_LocalId,
                                      l_ComponentTypeId)) {
          return;
        }

        for (auto it = get_bindings().begin();
             it != get_bindings().end();) {
          if (it->local_id == l_LocalId &&
              Util::Handle::type_id(it->componentType) ==
                  l_ComponentTypeId &&
              p_BindPropertyName == it->propertyName) {
            it = get_bindings().erase(it);
          } else {
            it++;
          }
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_clear_bindings
      }

      uint32_t WidgetAsset::create_instance(u32 &p_PageIndex,
                                            u32 &p_SlotIndex)
      {
        u32 l_Index = 0;
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        bool l_FoundIndex = false;

        for (; !l_FoundIndex &&
               l_PageIndex < static_cast<u32>(ms_Pages.size());
             ++l_PageIndex) {
          for (l_SlotIndex = 0;
               l_SlotIndex < ms_Pages[l_PageIndex]->size;
               ++l_SlotIndex) {
            if (!ms_Pages[l_PageIndex]
                     ->slots[l_SlotIndex]
                     .m_Occupied) {
              l_FoundIndex = true;
              break;
            }
            l_Index++;
          }
          if (l_FoundIndex) {
            break;
          }
        }
        if (!l_FoundIndex) {
          l_SlotIndex = 0;
          l_PageIndex = create_page();
        }
        ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Occupied = true;
        p_PageIndex = l_PageIndex;
        p_SlotIndex = l_SlotIndex;
        return l_Index;
      }

      u32 WidgetAsset::create_page()
      {
        const u32 l_Capacity = get_capacity();
        LOW_ASSERT((l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
                   "Could not increase capacity for WidgetAsset.");

        Low::Util::Instances::Page *l_Page =
            new Low::Util::Instances::Page;
        Low::Util::Instances::initialize_page(
            l_Page, WidgetAsset::Data::get_size(), ms_PageSize);
        ms_Pages.push_back(l_Page);

        ms_Capacity = l_Capacity + l_Page->size;
        return static_cast<u32>(ms_Pages.size() - 1);
      }

      bool WidgetAsset::get_page_for_index(const u32 p_Index,
                                           u32 &p_PageIndex,
                                           u32 &p_SlotIndex)
      {
        if (p_Index >= get_capacity()) {
          p_PageIndex = LOW_UINT32_MAX;
          p_SlotIndex = LOW_UINT32_MAX;
          return false;
        }
        p_PageIndex = p_Index / ms_PageSize;
        if (p_PageIndex > (ms_Pages.size() - 1)) {
          return false;
        }
        p_SlotIndex = p_Index - (ms_PageSize * p_PageIndex);
        return true;
      }

      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_TYPE_CODE

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_TYPE_CODE

    } // namespace UI
  }   // namespace Core
} // namespace Low
