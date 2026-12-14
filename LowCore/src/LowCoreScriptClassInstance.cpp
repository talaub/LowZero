#include "LowCoreScriptClassInstance.h"

#include <algorithm>

#include "LowUtil.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilProfiler.h"
#include "LowUtilConfig.h"
#include "LowUtilHashing.h"
#include "LowUtilSerialization.h"
#include "LowUtilObserverManager.h"

// LOW_CODEGEN:BEGIN:CUSTOM:SOURCE_CODE

#include "LowCoreScriptClass.h"
#include "LowCoreScripting.h"
#include <angelscript.h>
#include <scriptarray/scriptarray.h>
#include <string>
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Core {
    namespace Scripting {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

      namespace {
        Util::Map<void *, ClassInstance> g_InstanceByScriptObject;

        void register_script_object_instance(void *p_ScriptObject,
                                             ClassInstance p_Instance)
        {
          g_InstanceByScriptObject[p_ScriptObject] = p_Instance;
        }

        void unregister_script_object_instance(void *p_ScriptObject)
        {
          g_InstanceByScriptObject.erase(p_ScriptObject);
        }
      } // namespace

      ClassInstance
      find_instance_by_script_object(void *p_ScriptObject)
      {
        auto l_Pos = g_InstanceByScriptObject.find(p_ScriptObject);
        if (l_Pos == g_InstanceByScriptObject.end()) {
          return Low::Util::Handle::DEAD;
        }
        return l_Pos->second;
      }
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      u16 ClassInstance::ms_TypeId = 0;
      const Low::Util::TypeIdentifier
          ClassInstance::IDENTIFIER(LOW_NAME(1181529166),
                                    LOW_NAME(3104120572));
      uint32_t ClassInstance::ms_Capacity = 0u;
      uint32_t ClassInstance::ms_PageSize = 0u;
      Low::Util::List<ClassInstance>
          ClassInstance::ms_LivingInstances;
      Low::Util::List<Low::Util::Instances::Page *>
          ClassInstance::ms_Pages;

      Low::Util::Handle ClassInstance::_make(Low::Util::Name p_Name)
      {
        return make(p_Name).get_id();
      }

      ClassInstance ClassInstance::make(Low::Util::Name p_Name)
      {
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        uint32_t l_Index = create_instance(l_PageIndex, l_SlotIndex);

        ClassInstance l_Handle;
        l_Handle.m_Data.m_Index = l_Index;
        l_Handle.m_Data.m_Generation =
            ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
        l_Handle.m_Data.m_Type = ClassInstance::ms_TypeId;

        ACCESSOR_TYPE_SOA(l_Handle, ClassInstance, name,
                          Low::Util::Name) = Low::Util::Name(0u);

        l_Handle.set_name(p_Name);

        ms_LivingInstances.push_back(l_Handle);

        // LOW_CODEGEN:BEGIN:CUSTOM:MAKE

        // LOW_CODEGEN::END::CUSTOM:MAKE

        return l_Handle;
      }

      void ClassInstance::destroy()
      {
        LOW_ASSERT(is_alive(), "Cannot destroy dead object");

        {
          // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY

          asIScriptObject *l_Object = (asIScriptObject *)_ptr();
          if (l_Object) {
            unregister_script_object_instance(l_Object);
            l_Object->Release();
          }
          // LOW_CODEGEN::END::CUSTOM:DESTROY
        }

        broadcast_observable(OBSERVABLE_DESTROY);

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

      void ClassInstance::initialize()
      {
        const Low::Util::TypeIdentifier l_IdentifierNames(
            N(LowCore), N(ClassInstance));

        // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE

        // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

        ms_Capacity = Low::Util::Config::get_capacity(
            N(LowCore), N(ClassInstance));

        ms_PageSize = Low::Math::Util::clamp(
            Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
        {
          u32 l_Capacity = 0u;
          while (l_Capacity < ms_Capacity) {
            Low::Util::Instances::Page *i_Page =
                new Low::Util::Instances::Page;
            Low::Util::Instances::initialize_page(
                i_Page, ClassInstance::Data::get_size(), ms_PageSize);
            ms_Pages.push_back(i_Page);
            l_Capacity += ms_PageSize;
          }
          ms_Capacity = l_Capacity;
        }

        Low::Util::RTTI::TypeInfo l_TypeInfo;
        l_TypeInfo.name = N(ClassInstance);
        l_TypeInfo.typeId = ms_TypeId;
        l_TypeInfo.get_capacity = &get_capacity;
        l_TypeInfo.is_alive = &ClassInstance::is_alive;
        l_TypeInfo.destroy = &ClassInstance::destroy;
        l_TypeInfo.serialize = &ClassInstance::serialize;
        l_TypeInfo.deserialize = &ClassInstance::deserialize;
        l_TypeInfo.find_by_index = &ClassInstance::_find_by_index;
        l_TypeInfo.notify = &ClassInstance::_notify;
        l_TypeInfo.post_load = nullptr;
        l_TypeInfo.find_by_name = &ClassInstance::_find_by_name;
        l_TypeInfo.make_component = nullptr;
        l_TypeInfo.make_default = &ClassInstance::_make;
        l_TypeInfo.duplicate_default = &ClassInstance::_duplicate;
        l_TypeInfo.duplicate_component = nullptr;
        l_TypeInfo.get_living_instances =
            reinterpret_cast<Low::Util::RTTI::LivingInstancesGetter>(
                &ClassInstance::living_instances);
        l_TypeInfo.get_living_count = &ClassInstance::living_count;
        l_TypeInfo.component = false;
        l_TypeInfo.uiComponent = false;
        {
          // Property: script_class
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(script_class);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(ClassInstance::Data, script_class);
          l_PropertyInfo.size =
              sizeof(ClassInstance::Data::script_class);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.get_script_class();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, ClassInstance,
                                              script_class, uint64_t);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.set_script_class(*(uint64_t *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            ClassInstance l_Handle = p_Handle.get_id();
            *((uint64_t *)p_Data) = l_Handle.get_script_class();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: script_class
        }
        {
          // Property: reload_index
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(reload_index);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(ClassInstance::Data, reload_index);
          l_PropertyInfo.size =
              sizeof(ClassInstance::Data::reload_index);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT32;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.get_reload_index();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, ClassInstance,
                                              reload_index, uint32_t);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.set_reload_index(*(uint32_t *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            ClassInstance l_Handle = p_Handle.get_id();
            *((uint32_t *)p_Data) = l_Handle.get_reload_index();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: reload_index
        }
        {
          // Property: ptr
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(ptr);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(ClassInstance::Data, ptr);
          l_PropertyInfo.size = sizeof(ClassInstance::Data::ptr);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            return nullptr;
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.set_ptr(*(char **)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {};
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: ptr
        }
        {
          // Property: name
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(name);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(ClassInstance::Data, name);
          l_PropertyInfo.size = sizeof(ClassInstance::Data::name);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::NAME;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.get_name();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, ClassInstance,
                                              name, Low::Util::Name);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            ClassInstance l_Handle = p_Handle.get_id();
            l_Handle.set_name(*(Low::Util::Name *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            ClassInstance l_Handle = p_Handle.get_id();
            *((Low::Util::Name *)p_Data) = l_Handle.get_name();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: name
        }
        {
          // Function: needs_refresh
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(needs_refresh);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::BOOL;
          l_FunctionInfo.handleType = 0;
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: needs_refresh
        }
        {
          // Function: get_ptr
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(get_ptr);
          l_FunctionInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_FunctionInfo.handleType = 0;
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: get_ptr
        }
        {
          // Function: get_stored_ptr_no_lazy_initialization
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name =
              N(get_stored_ptr_no_lazy_initialization);
          l_FunctionInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_FunctionInfo.handleType = 0;
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: get_stored_ptr_no_lazy_initialization
        }
        {
          // Function: spawn
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(spawn);
          l_FunctionInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_FunctionInfo.handleType = 0;
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: spawn
        }
        {
          // Function: set_member
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(set_member);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_MemberName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Value);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Size);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: set_member
        }
        {
          // Function: set_member_handle
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(set_member_handle);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_MemberName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Value);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::Scripting::ClassInstance::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: set_member_handle
        }
        {
          // Function: set_member_variant
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(set_member_variant);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_MemberName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Value);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: set_member_variant
        }
        {
          // Function: get_member
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(get_member);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
          l_FunctionInfo.handleType = 0;
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_MemberName);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Value);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Size);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: get_member
        }
        {
          // Function: make
          Low::Util::RTTI::FunctionInfo l_FunctionInfo;
          l_FunctionInfo.name = N(make);
          l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_FunctionInfo.handleType =
              Low::Core::Scripting::ClassInstance::type_id();
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_Name);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::NAME;
            l_ParameterInfo.handleType = 0;
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          {
            Low::Util::RTTI::ParameterInfo l_ParameterInfo;
            l_ParameterInfo.name = N(p_ScriptClass);
            l_ParameterInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_ParameterInfo.handleType =
                Low::Core::Scripting::Class::type_id();
            l_FunctionInfo.parameters.push_back(l_ParameterInfo);
          }
          l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
          // End function: make
        }
        ms_TypeId = Low::Util::Handle::register_type_info(IDENTIFIER,
                                                          l_TypeInfo);

        // LOW_CODEGEN:BEGIN:CUSTOM:POSTINITIALIZE

        // LOW_CODEGEN::END::CUSTOM:POSTINITIALIZE
      }

      void ClassInstance::cleanup()
      {
        Low::Util::List<ClassInstance> l_Instances =
            ms_LivingInstances;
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

      Low::Util::Handle
      ClassInstance::_find_by_index(uint32_t p_Index)
      {
        return find_by_index(p_Index).get_id();
      }

      ClassInstance ClassInstance::find_by_index(uint32_t p_Index)
      {
        LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

        ClassInstance l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Type = ClassInstance::ms_TypeId;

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

      ClassInstance ClassInstance::create_handle_by_index(u32 p_Index)
      {
        if (p_Index < get_capacity()) {
          return find_by_index(p_Index);
        }

        ClassInstance l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Generation = 0;
        l_Handle.m_Data.m_Type = ClassInstance::ms_TypeId;

        return l_Handle;
      }

      bool ClassInstance::is_alive() const
      {
        if (m_Data.m_Type != ClassInstance::ms_TypeId) {
          return false;
        }
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        if (!get_page_for_index(get_index(), l_PageIndex,
                                l_SlotIndex)) {
          return false;
        }
        Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
        return m_Data.m_Type == ClassInstance::ms_TypeId &&
               l_Page->slots[l_SlotIndex].m_Occupied &&
               l_Page->slots[l_SlotIndex].m_Generation ==
                   m_Data.m_Generation;
      }

      uint32_t ClassInstance::get_capacity()
      {
        return ms_Capacity;
      }

      Low::Util::Handle
      ClassInstance::_find_by_name(Low::Util::Name p_Name)
      {
        return find_by_name(p_Name).get_id();
      }

      ClassInstance
      ClassInstance::find_by_name(Low::Util::Name p_Name)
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

      ClassInstance
      ClassInstance::duplicate(Low::Util::Name p_Name) const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE

        LOW_ASSERT_WARN(false, "Not implemented");
        return 0;
        // LOW_CODEGEN::END::CUSTOM:DUPLICATE
      }

      ClassInstance ClassInstance::duplicate(ClassInstance p_Handle,
                                             Low::Util::Name p_Name)
      {
        return p_Handle.duplicate(p_Name);
      }

      Low::Util::Handle
      ClassInstance::_duplicate(Low::Util::Handle p_Handle,
                                Low::Util::Name p_Name)
      {
        ClassInstance l_ClassInstance = p_Handle.get_id();
        return l_ClassInstance.duplicate(p_Name);
      }

      void
      ClassInstance::serialize(Low::Util::Serial::Node &p_Node) const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER

        // LOW_CODEGEN::END::CUSTOM:SERIALIZER
      }

      void ClassInstance::serialize(Low::Util::Handle p_Handle,
                                    Low::Util::Serial::Node &p_Node)
      {
        ClassInstance l_ClassInstance = p_Handle.get_id();
        l_ClassInstance.serialize(p_Node);
      }

      Low::Util::Handle
      ClassInstance::deserialize(Low::Util::Serial::Node &p_Node,
                                 Low::Util::Handle p_Creator)
      {

        // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER

        return Util::Handle::DEAD;
        // LOW_CODEGEN::END::CUSTOM:DESERIALIZER
      }

      void ClassInstance::broadcast_observable(
          Low::Util::Name p_Observable) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        Low::Util::notify(l_Key);
      }

      u64 ClassInstance::observe(
          Low::Util::Name p_Observable,
          Low::Util::Function<void(Low::Util::Handle,
                                   Low::Util::Name)>
              p_Observer) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        return Low::Util::observe(l_Key, p_Observer);
      }

      u64 ClassInstance::observe(Low::Util::Name p_Observable,
                                 Low::Util::Handle p_Observer) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        return Low::Util::observe(l_Key, p_Observer);
      }

      void ClassInstance::notify(Low::Util::Handle p_Observed,
                                 Low::Util::Name p_Observable)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY

        // LOW_CODEGEN::END::CUSTOM:NOTIFY
      }

      void ClassInstance::_notify(Low::Util::Handle p_Observer,
                                  Low::Util::Handle p_Observed,
                                  Low::Util::Name p_Observable)
      {
        ClassInstance l_ClassInstance = p_Observer.get_id();
        l_ClassInstance.notify(p_Observed, p_Observable);
      }

      uint64_t ClassInstance::get_script_class() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_script_class

        // LOW_CODEGEN::END::CUSTOM:GETTER_script_class

        return TYPE_SOA(ClassInstance, script_class, uint64_t);
      }
      void ClassInstance::set_script_class(uint64_t p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_script_class

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_script_class

        // Set new value
        TYPE_SOA(ClassInstance, script_class, uint64_t) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_script_class

        // LOW_CODEGEN::END::CUSTOM:SETTER_script_class

        broadcast_observable(N(script_class));
      }

      uint32_t ClassInstance::get_reload_index() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_reload_index

        // LOW_CODEGEN::END::CUSTOM:GETTER_reload_index

        return TYPE_SOA(ClassInstance, reload_index, uint32_t);
      }
      void ClassInstance::set_reload_index(uint32_t p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_reload_index

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_reload_index

        // Set new value
        TYPE_SOA(ClassInstance, reload_index, uint32_t) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_reload_index

        // LOW_CODEGEN::END::CUSTOM:SETTER_reload_index

        broadcast_observable(N(reload_index));
      }

      char *ClassInstance::_ptr() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_ptr

        // LOW_CODEGEN::END::CUSTOM:GETTER_ptr

        return TYPE_SOA(ClassInstance, ptr, char *);
      }
      void ClassInstance::set_ptr(char *p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_ptr

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_ptr

        // Set new value
        TYPE_SOA(ClassInstance, ptr, char *) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_ptr

        // LOW_CODEGEN::END::CUSTOM:SETTER_ptr

        broadcast_observable(N(ptr));
      }

      Low::Util::Name ClassInstance::get_name() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_name

        // LOW_CODEGEN::END::CUSTOM:GETTER_name

        return TYPE_SOA(ClassInstance, name, Low::Util::Name);
      }
      void ClassInstance::set_name(Low::Util::Name p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_name

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_name

        // Set new value
        TYPE_SOA(ClassInstance, name, Low::Util::Name) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_name

        // LOW_CODEGEN::END::CUSTOM:SETTER_name

        broadcast_observable(N(name));
      }

      bool ClassInstance::needs_refresh()
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_needs_refresh

        ScriptClass l_Class = get_script_class();
        if (l_Class.needs_refresh()) {
          return true;
        }
        return l_Class.get_reload_index() != get_reload_index();
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_needs_refresh
      }

      char *ClassInstance::get_ptr()
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_ptr

        if (needs_refresh()) {
          asIScriptObject *l_OldPtr = (asIScriptObject *)_ptr();
          if (l_OldPtr) {
            l_OldPtr->Release();
          }
          set_ptr(spawn());
          fill_member_fields(*this);
        }

        return _ptr();
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_ptr
      }

      char *ClassInstance::get_stored_ptr_no_lazy_initialization()
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_stored_ptr_no_lazy_initialization
        return _ptr();
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_stored_ptr_no_lazy_initialization
      }

      char *ClassInstance::spawn()
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_spawn

        ScriptClass l_Class = get_script_class();
        LOW_ASSERT(l_Class.is_valid(),
                   "Can't spawn instance of class that is invalid.");

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        asIScriptEngine *l_Engine = l_Type->GetEngine();

        void *l_ObjRaw = l_Engine->CreateScriptObject(l_Type);
        LOW_ASSERT(l_ObjRaw,
                   "Failed to create script class instance.");

        set_reload_index(l_Class.get_reload_index());

        // TODO: Kinda unnecessary
        asIScriptObject *l_Object =
            reinterpret_cast<asIScriptObject *>(l_ObjRaw);

        register_script_object_instance(l_Object, *this);

        return (char *)l_Object;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_spawn
      }

      void ClassInstance::set_member(Low::Util::Name p_MemberName,
                                     const void *p_Value,
                                     size_t p_Size)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_set_member
        ScriptClass l_Class = get_script_class();

        asIScriptObject *l_Object = (asIScriptObject *)get_ptr();

        const int l_PropertyIndex =
            l_Class.get_members()[p_MemberName].index;

        void *l_DataAdr =
            l_Object->GetAddressOfProperty(l_PropertyIndex);

        int l_TypeId = 0;
        l_Object->GetObjectType()->GetProperty(l_PropertyIndex,
                                               nullptr, &l_TypeId);

        static const int l_StringTypeId =
            get_engine()->GetTypeIdByDecl("string");

        asITypeInfo *l_MemberType =
            get_engine()->GetTypeInfoById(l_TypeId);

        if (l_TypeId == l_StringTypeId) {
          const Low::Util::String &l_Value =
              *((const Low::Util::String *)p_Value);
          *((std::string *)l_DataAdr) = std::string(l_Value.c_str());
        } else if (l_MemberType &&
                   (l_MemberType->GetFlags() & asOBJ_TEMPLATE) &&
                   Low::Util::String(l_MemberType->GetName()) ==
                       "array") {
          // p_Value points to tightly packed elements, p_Size is the
          // total byte size. Replaces the array contents.
          CScriptArray *l_Array =
              static_cast<CScriptArray *>(l_DataAdr);
          LOW_ASSERT(l_Array, "Array member is not initialized.");

          const int l_ElementTypeId = l_Array->GetElementTypeId();
          LOW_ASSERT(
              !(l_ElementTypeId & asTYPEID_OBJHANDLE),
              "set_member does not support arrays of handles.");

          size_t l_ElementSize = 0;
          if (l_ElementTypeId & asTYPEID_MASK_OBJECT) {
            asITypeInfo *l_ElementType =
                get_engine()->GetTypeInfoById(l_ElementTypeId);
            LOW_ASSERT(l_ElementType &&
                           (l_ElementType->GetFlags() & asOBJ_VALUE),
                       "set_member only supports arrays of "
                       "primitives or value types.");
            l_ElementSize = l_ElementType->GetSize();
          } else {
            l_ElementSize =
                get_engine()->GetSizeOfPrimitiveType(l_ElementTypeId);
          }
          LOW_ASSERT(l_ElementSize > 0,
                     "Unknown array element size.");
          LOW_ASSERT(p_Size % l_ElementSize == 0,
                     "Array data size is not a multiple of the "
                     "element size.");

          const size_t l_Count = p_Size / l_ElementSize;
          l_Array->Resize((asUINT)l_Count);

          for (size_t i = 0; i < l_Count; ++i) {
            l_Array->SetValue(
                (asUINT)i,
                (void *)((const char *)p_Value + i * l_ElementSize));
          }
        } else {
          memcpy(l_DataAdr, p_Value, p_Size);
        }

        // LOW_CODEGEN::END::CUSTOM:FUNCTION_set_member
      }

      void ClassInstance::set_member_handle(
          Low::Util::Name p_MemberName,
          Low::Core::Scripting::ClassInstance p_Value)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_set_member_handle
        ScriptClass l_Class = get_script_class();
        const auto l_Member =
            l_Class.get_members().find(p_MemberName);
        LOW_ASSERT(l_Member != l_Class.get_members().end(),
                   "Script class member does not exist.");

        asIScriptObject *l_Object = (asIScriptObject *)get_ptr();
        const int l_PropertyIndex = l_Member->second.index;
        int l_TypeId = 0;
        l_Object->GetObjectType()->GetProperty(l_PropertyIndex,
                                               nullptr, &l_TypeId);
        LOW_ASSERT(l_TypeId & asTYPEID_OBJHANDLE,
                   "Script class member is not an object handle.");

        asITypeInfo *l_MemberType = get_engine()->GetTypeInfoById(
            l_TypeId &
            ~(asTYPEID_OBJHANDLE | asTYPEID_HANDLETOCONST));
        LOW_ASSERT(l_MemberType,
                   "Could not resolve script class member type.");

        asIScriptObject *l_NewObject = nullptr;
        if (p_Value.is_alive()) {
          l_NewObject = (asIScriptObject *)p_Value.get_ptr();
          asITypeInfo *l_ValueType = l_NewObject->GetObjectType();
          LOW_ASSERT(
              l_ValueType == l_MemberType ||
                  l_ValueType->DerivesFrom(l_MemberType) ||
                  l_ValueType->Implements(l_MemberType),
              "Script class member handle type does not match.");
        }

        asIScriptObject **l_MemberAddress =
            (asIScriptObject **)l_Object->GetAddressOfProperty(
                l_PropertyIndex);
        LOW_ASSERT(l_MemberAddress,
                   "Could not get script class member address.");

        if (l_NewObject) {
          l_NewObject->AddRef();
        }
        asIScriptObject *l_OldObject = *l_MemberAddress;
        *l_MemberAddress = l_NewObject;
        if (l_OldObject) {
          l_OldObject->Release();
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_set_member_handle
      }

      void ClassInstance::set_member_variant(
          Low::Util::Name p_MemberName,
          const Low::Util::Variant &p_Value)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_set_member_variant
        if (p_Value.get_type() == Util::VariantType::String) {
          const Util::String l_String = p_Value.as_string();
          set_member(p_MemberName, &l_String, sizeof(Util::String));
        } else if (p_Value.get_type() ==
                   Util::VariantType::ListValue) {
          const Util::List<uint8_t> l_Bytes = p_Value.to_bytes();
          set_member(p_MemberName, l_Bytes.data(), l_Bytes.size());
        } else {
          set_member(p_MemberName, p_Value.get_data(),
                     p_Value.get_size());
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_set_member_variant
      }

      void ClassInstance::get_member(Low::Util::Name p_MemberName,
                                     void *p_Value, size_t p_Size)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_member
        ScriptClass l_Class = get_script_class();

        asIScriptObject *l_Object = (asIScriptObject *)get_ptr();

        auto l_MemberPos = l_Class.get_members().find(p_MemberName);

        if (l_MemberPos == l_Class.get_members().end()) {
          p_Value = nullptr;
          p_Size = 0;
          return;
        }

        const int l_PropertyIndex = l_MemberPos->second.index;

        void *l_DataAdr =
            l_Object->GetAddressOfProperty(l_PropertyIndex);

        int l_TypeId = 0;
        l_Object->GetObjectType()->GetProperty(l_PropertyIndex,
                                               nullptr, &l_TypeId);

        static const int l_StringTypeId =
            get_engine()->GetTypeIdByDecl("string");

        if (l_TypeId == l_StringTypeId) {
          const std::string &l_Value =
              *((const std::string *)l_DataAdr);
          *((Low::Util::String *)p_Value) =
              Low::Util::String(l_Value.c_str());
        } else {
          memcpy(p_Value, l_DataAdr, p_Size);
        }
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_member
      }

      Low::Core::Scripting::ClassInstance
      ClassInstance::make(Low::Util::Name p_Name,
                          Low::Core::Scripting::Class p_ScriptClass)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_make

        LOW_ASSERT(p_ScriptClass.is_alive(),
                   "Cannot create instance of dead class.");
        LOW_ASSERT(p_ScriptClass.is_valid(),
                   "Cannot create instance of invalid script class.");

        ClassInstance l_Instance = make(p_Name);
        l_Instance.set_script_class(p_ScriptClass.get_id());
        l_Instance.set_reload_index(p_ScriptClass.get_reload_index());

        l_Instance.set_ptr(l_Instance.spawn());
        fill_member_fields(l_Instance);

        return l_Instance;
        // LOW_CODEGEN::END::CUSTOM:FUNCTION_make
      }

      uint32_t ClassInstance::create_instance(u32 &p_PageIndex,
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

      u32 ClassInstance::create_page()
      {
        const u32 l_Capacity = get_capacity();
        LOW_ASSERT((l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
                   "Could not increase capacity for ClassInstance.");

        Low::Util::Instances::Page *l_Page =
            new Low::Util::Instances::Page;
        Low::Util::Instances::initialize_page(
            l_Page, ClassInstance::Data::get_size(), ms_PageSize);
        ms_Pages.push_back(l_Page);

        ms_Capacity = l_Capacity + l_Page->size;
        return static_cast<u32>(ms_Pages.size() - 1);
      }

      bool ClassInstance::get_page_for_index(const u32 p_Index,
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

      static bool set_arg(asIScriptContext *p_Context, asUINT p_Index,
                          const void *p_Value, const char *p_TypeKey)
      {
        if (strcmp(p_TypeKey, "bool") == 0) {
          return p_Context->SetArgByte(
                     p_Index,
                     static_cast<asBYTE>(
                         (*(const bool *)p_Value) ? 1 : 0)) >= 0;
        } else if (strcmp(p_TypeKey, "int8") == 0) {
          return p_Context->SetArgByte(
                     p_Index, static_cast<asBYTE>(
                                  *(const int8_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint8") == 0) {
          return p_Context->SetArgByte(
                     p_Index, static_cast<asBYTE>(
                                  *(const uint8_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int16") == 0) {
          return p_Context->SetArgWord(
                     p_Index, static_cast<asWORD>(
                                  *(const int16_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint16") == 0) {
          return p_Context->SetArgWord(
                     p_Index, static_cast<asWORD>(
                                  *(const uint16_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int32") == 0 ||
                   strcmp(p_TypeKey, "int") == 0) {
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(
                                  *(const int32_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint32") == 0 ||
                   strcmp(p_TypeKey, "u32") == 0) {
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(
                                  *(const uint32_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int64") == 0) {
          return p_Context->SetArgQWord(
                     p_Index, static_cast<asQWORD>(
                                  *(const int64_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint64") == 0 ||
                   strcmp(p_TypeKey, "u64") == 0) {
          return p_Context->SetArgQWord(
                     p_Index, static_cast<asQWORD>(
                                  *(const uint64_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "float") == 0) {
          return p_Context->SetArgFloat(p_Index,
                                        *(const float *)p_Value) >= 0;
        } else if (strcmp(p_TypeKey, "double") == 0) {
          return p_Context->SetArgDouble(
                     p_Index, *(const double *)p_Value) >= 0;
        } else if (strcmp(p_TypeKey, "pointer") == 0) {
          return p_Context->SetArgAddress(
                     p_Index, const_cast<void *>(p_Value)) >= 0;
        } else {
          return p_Context->SetArgObject(
                     p_Index, const_cast<void *>(p_Value)) >= 0;
        }
      }

      bool ClassInstance::call_method_internal(
          const char *p_Declaration, const void *const *p_Args,
          const char *const *p_TypeKeys, uint32_t p_ArgCount)
      {
        ScriptClass l_Class = get_script_class();

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Type) {
          return false;
        }

        asIScriptObject *l_ScriptObject =
            (asIScriptObject *)get_ptr();
        if (!l_ScriptObject) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Type->GetMethodByDecl(p_Declaration);
        if (!l_Function) {
          return false;
        }

        asIScriptContext *l_Context =
            l_Type->GetEngine()->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0) {
          l_Type->GetEngine()->ReturnContext(l_Context);
          return false;
        }

        if (l_Context->SetObject(l_ScriptObject) < 0) {
          l_Type->GetEngine()->ReturnContext(l_Context);
          return false;
        }

        for (uint32_t i = 0; i < p_ArgCount; ++i) {
          if (!set_arg(l_Context, i, p_Args[i], p_TypeKeys[i])) {
            l_Type->GetEngine()->ReturnContext(l_Context);
            return false;
          }
        }

        const int l_Result = l_Context->Execute();
        if (l_Result == asEXECUTION_EXCEPTION) {
          int l_Column = 0;
          const char *l_Section = nullptr;
          const int l_Line = l_Context->GetExceptionLineNumber(
              &l_Column, &l_Section);
          asIScriptFunction *l_ExceptionFunction =
              l_Context->GetExceptionFunction();
          LOW_LOG_ERROR
              << "AngelScript exception in "
              << (l_ExceptionFunction
                      ? l_ExceptionFunction->GetDeclaration()
                      : p_Declaration)
              << " at " << (l_Section ? l_Section : "<unknown>")
              << ":" << l_Line << ":" << l_Column << ": "
              << l_Context->GetExceptionString() << LOW_LOG_END;
        } else if (l_Result != asEXECUTION_FINISHED) {
          LOW_LOG_ERROR << "AngelScript execution of "
                        << p_Declaration << " stopped with code "
                        << l_Result << LOW_LOG_END;
        }
        l_Type->GetEngine()->ReturnContext(l_Context);

        return l_Result == asEXECUTION_FINISHED;
      }

      bool ClassInstance::call_method_get_return(
          Low::Util::Name p_MethodName, void *p_ReturnValue,
          size_t p_ReturnSize)
      {
        ScriptClass l_Class = get_script_class();

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Type) {
          return false;
        }

        asIScriptObject *l_ScriptObject =
            (asIScriptObject *)get_ptr();
        if (!l_ScriptObject) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Type->GetMethodByName(p_MethodName.c_str());
        if (!l_Function) {
          return false;
        }

        asIScriptEngine *l_Engine = l_Type->GetEngine();
        asIScriptContext *l_Context = l_Engine->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0 ||
            l_Context->SetObject(l_ScriptObject) < 0) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        const int l_Result = l_Context->Execute();
        if (l_Result != asEXECUTION_FINISHED) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        void *l_ReturnAddress = l_Context->GetAddressOfReturnValue();
        if (!l_ReturnAddress) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        static const int l_StringTypeId =
            get_engine()->GetTypeIdByDecl("string");

        if (l_Function->GetReturnTypeId() == l_StringTypeId) {
          const std::string &l_Value =
              *((const std::string *)l_ReturnAddress);
          *((Low::Util::String *)p_ReturnValue) =
              Low::Util::String(l_Value.c_str());
        } else {
          memcpy(p_ReturnValue, l_ReturnAddress, p_ReturnSize);
        }

        l_Engine->ReturnContext(l_Context);
        return true;
      }

      bool
      ClassInstance::call_method_by_name(Low::Util::Name p_MethodName)
      {
        ScriptClass l_Class = get_script_class();

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Type) {
          return false;
        }

        asIScriptObject *l_ScriptObject =
            (asIScriptObject *)get_ptr();
        if (!l_ScriptObject) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Type->GetMethodByName(p_MethodName.c_str());
        if (!l_Function) {
          return false;
        }

        asIScriptEngine *l_Engine = l_Type->GetEngine();
        asIScriptContext *l_Context = l_Engine->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0 ||
            l_Context->SetObject(l_ScriptObject) < 0) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        const int l_Result = l_Context->Execute();
        l_Engine->ReturnContext(l_Context);

        return l_Result == asEXECUTION_FINISHED;
      }

      bool ClassInstance::call_method_by_name(
          Low::Util::Name p_MethodName,
          const Low::Util::List<Low::Util::Variant> &p_Args)
      {
        ScriptClass l_Class = get_script_class();

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Type) {
          return false;
        }

        asIScriptObject *l_ScriptObject =
            (asIScriptObject *)get_ptr();
        if (!l_ScriptObject) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Type->GetMethodByName(p_MethodName.c_str());
        if (!l_Function) {
          return false;
        }

        if (l_Function->GetParamCount() != p_Args.size()) {
          return false;
        }

        asIScriptEngine *l_Engine = l_Type->GetEngine();
        asIScriptContext *l_Context = l_Engine->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0 ||
            l_Context->SetObject(l_ScriptObject) < 0) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        for (u32 i = 0; i < p_Args.size(); ++i) {
          if (!set_variant_arg(l_Context, i, p_Args[i])) {
            l_Engine->ReturnContext(l_Context);
            return false;
          }
        }

        const int l_Result = l_Context->Execute();
        l_Engine->ReturnContext(l_Context);

        return l_Result == asEXECUTION_FINISHED;
      }

      bool ClassInstance::get_method_signature(
          Low::Util::Name p_MethodName,
          DelegateSignature &p_Signature)
      {
        ScriptClass l_Class = get_script_class();

        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Type) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Type->GetMethodByName(p_MethodName.c_str());
        if (!l_Function) {
          return false;
        }

        p_Signature = delegate_signature_from_function(l_Function);
        return true;
      }
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_TYPE_CODE

    } // namespace Scripting
  }   // namespace Core
} // namespace Low
