#pragma once

#include "LowCoreApi.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE

#include "LowCoreScriptModule.h"
#include "LowCoreScriptClassInstance.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Core {
    namespace Scripting {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
      struct ClassMemberField
      {
        int index;
        Util::Name name;
        u32 property_type;
        Util::String type_string;
        Util::List<Util::Serial::Node> annotations;

        const Util::Serial::Node *
        get_annotation(const Util::String &p_Annotation) const
        {
          for (const Util::Serial::Node &i_Annotation : annotations) {
            const Util::Serial::Node *i_Value =
                i_Annotation.find(p_Annotation.c_str());
            if (i_Value) {
              return i_Value;
            }
          }
          return nullptr;
        }

        bool has_annotation(const Util::String &p_Annotation) const
        {
          return get_annotation(p_Annotation) != nullptr;
        }
      };
      struct InputParameter
      {
        // Util::Name name;
        u32 type;
      };
      struct ClassMemberMethod
      {
        // int index;
        Util::Name name;
        u32 return_type;
        Util::List<InputParameter> parameters;
      };
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      struct LOW_CORE_API Class : public Low::Util::Handle
      {
      public:
        struct Data
        {
        public:
          Low::Core::Scripting::Module module;
          char *as_class;
          uint32_t reload_index;
          Low::Util::Map<Low::Util::Name,
                         Low::Core::Scripting::ClassMemberField>
              members;
          Low::Util::Map<Low::Util::Name,
                         Low::Core::Scripting::ClassMemberMethod>
              methods;
          Low::Util::List<Low::Util::Serial::Node> annotations;
          Low::Util::Name name;

          static size_t get_size()
          {
            return sizeof(Data);
          }
        };

      private:
        static u16 ms_TypeId;

      public:
#pragma warning(push)
#pragma warning(disable : 4251)
        static Low::Util::List<Low::Util::Instances::Page *> ms_Pages;
        static Low::Util::List<Class> ms_LivingInstances;
#pragma warning(pop)

        const static Low::Util::TypeIdentifier IDENTIFIER;

        [[nodiscard]] static u16 type_id()
        {
          return ms_TypeId;
        }

        static Class make(Low::Util::Name p_Name);
        static Low::Util::Handle _make(Low::Util::Name p_Name);
        explicit Class(const Class &p_Copy)
            : Low::Util::Handle(p_Copy.m_Id)
        {
        }

        void destroy();

        static void initialize();
        static void cleanup();

        Class(u64 p_Id) : Low::Util::Handle(p_Id)
        {
        }
        Class() : Low::Util::Handle()
        {
        }
        Class(Low::Util::Handle p_Handle)
            : Low::Util::Handle(p_Handle.get_id())
        {
        }

        using Handle::operator=;

        Class &operator=(const Class &) = default;
        Class &operator=(Class &&) noexcept = default;

        static uint32_t living_count()
        {
          return static_cast<uint32_t>(ms_LivingInstances.size());
        }
        static Class *living_instances()
        {
          return ms_LivingInstances.data();
        }

        static Class create_handle_by_index(u32 p_Index);

        static Class find_by_index(uint32_t p_Index);
        static Low::Util::Handle _find_by_index(uint32_t p_Index);

        bool is_alive() const;

        u64 observe(Low::Util::Name p_Observable,
                    Low::Util::Handle p_Observer) const;
        u64 observe(Low::Util::Name p_Observable,
                    Low::Util::Function<void(Low::Util::Handle,
                                             Low::Util::Name)>
                        p_Observer) const;
        void notify(Low::Util::Handle p_Observed,
                    Low::Util::Name p_Observable);
        void broadcast_observable(Low::Util::Name p_Observable) const;

        static void _notify(Low::Util::Handle p_Observer,
                            Low::Util::Handle p_Observed,
                            Low::Util::Name p_Observable);

        static uint32_t get_capacity();

        void serialize(Low::Util::Serial::Node &p_Node) const;

        Class duplicate(Low::Util::Name p_Name) const;
        static Class duplicate(Class p_Handle,
                               Low::Util::Name p_Name);
        static Low::Util::Handle
        _duplicate(Low::Util::Handle p_Handle,
                   Low::Util::Name p_Name);

        static Class find_by_name(Low::Util::Name p_Name);
        static Low::Util::Handle
        _find_by_name(Low::Util::Name p_Name);

        static void serialize(Low::Util::Handle p_Handle,
                              Low::Util::Serial::Node &p_Node);
        static Low::Util::Handle
        deserialize(Low::Util::Serial::Node &p_Node,
                    Low::Util::Handle p_Creator);
        static bool is_alive(Low::Util::Handle p_Handle)
        {
          Class l_Handle = p_Handle.get_id();
          return l_Handle.is_alive();
        }

        static void destroy(Low::Util::Handle p_Handle)
        {
          _LOW_ASSERT(is_alive(p_Handle));
          Class l_Class = p_Handle.get_id();
          l_Class.destroy();
        }

        Low::Core::Scripting::Module get_module() const;
        void set_module(Low::Core::Scripting::Module p_Value);

        char *as_class() const;
        void set_as_class(char *p_Value);

        uint32_t get_reload_index() const;
        void set_reload_index(uint32_t p_Value);

        Low::Util::Map<Low::Util::Name,
                       Low::Core::Scripting::ClassMemberField> &
        get_members() const;
        void set_members(
            Low::Util::Map<Low::Util::Name,
                           Low::Core::Scripting::ClassMemberField>
                &p_Value);

        Low::Util::Map<Low::Util::Name,
                       Low::Core::Scripting::ClassMemberMethod> &
        get_methods() const;
        void set_methods(
            Low::Util::Map<Low::Util::Name,
                           Low::Core::Scripting::ClassMemberMethod>
                &p_Value);

        Low::Util::List<Low::Util::Serial::Node> &
        get_annotations() const;

        Low::Util::Name get_name() const;
        void set_name(Low::Util::Name p_Value);

        bool needs_refresh();
        bool is_valid();
        Low::Core::Scripting::ClassInstance
        spawn_instance(Low::Util::Name p_Name);
        static bool get_page_for_index(const u32 p_Index,
                                       u32 &p_PageIndex,
                                       u32 &p_SlotIndex);

      private:
        static u32 ms_Capacity;
        static u32 ms_PageSize;
        static u32 create_instance(u32 &p_PageIndex,
                                   u32 &p_SlotIndex);
        static u32 create_page();

        // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE

      public:
        ClassInstance create_instance();
        // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
      };

      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    } // namespace Scripting
  }   // namespace Core
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

namespace Low {
  namespace Core {
    typedef Scripting::Class ScriptClass;
  }
} // namespace Low
  // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
