#pragma once

#include "LowCoreApi.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE
#include "LowCoreScriptModule.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Core {
    namespace Scripting {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      struct LOW_CORE_API Function : public Low::Util::Handle
      {
      public:
        struct Data
        {
        public:
          char *ptr;
          Low::Core::Scripting::Module module;
          Low::Util::List<Low::Util::Serial::Node> annotations;
          Low::Util::String declaration;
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
        static Low::Util::List<Function> ms_LivingInstances;
#pragma warning(pop)

        const static Low::Util::TypeIdentifier IDENTIFIER;

        [[nodiscard]] static u16 type_id()
        {
          return ms_TypeId;
        }

        static Function make(Low::Util::Name p_Name);
        static Low::Util::Handle _make(Low::Util::Name p_Name);
        explicit Function(const Function &p_Copy)
            : Low::Util::Handle(p_Copy.m_Id)
        {
        }

        void destroy();

        static void initialize();
        static void cleanup();

        Function(u64 p_Id) : Low::Util::Handle(p_Id)
        {
        }
        Function() : Low::Util::Handle()
        {
        }
        Function(Low::Util::Handle p_Handle)
            : Low::Util::Handle(p_Handle.get_id())
        {
        }

        using Handle::operator=;

        Function &operator=(const Function &) = default;
        Function &operator=(Function &&) noexcept = default;

        static uint32_t living_count()
        {
          return static_cast<uint32_t>(ms_LivingInstances.size());
        }
        static Function *living_instances()
        {
          return ms_LivingInstances.data();
        }

        static Function create_handle_by_index(u32 p_Index);

        static Function find_by_index(uint32_t p_Index);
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

        Function duplicate(Low::Util::Name p_Name) const;
        static Function duplicate(Function p_Handle,
                                  Low::Util::Name p_Name);
        static Low::Util::Handle
        _duplicate(Low::Util::Handle p_Handle,
                   Low::Util::Name p_Name);

        static Function find_by_name(Low::Util::Name p_Name);
        static Low::Util::Handle
        _find_by_name(Low::Util::Name p_Name);

        static void serialize(Low::Util::Handle p_Handle,
                              Low::Util::Serial::Node &p_Node);
        static Low::Util::Handle
        deserialize(Low::Util::Serial::Node &p_Node,
                    Low::Util::Handle p_Creator);
        static bool is_alive(Low::Util::Handle p_Handle)
        {
          Function l_Handle = p_Handle.get_id();
          return l_Handle.is_alive();
        }

        static void destroy(Low::Util::Handle p_Handle)
        {
          _LOW_ASSERT(is_alive(p_Handle));
          Function l_Function = p_Handle.get_id();
          l_Function.destroy();
        }

        char *get_ptr() const;
        void set_ptr(char *p_Value);

        Low::Core::Scripting::Module get_module() const;
        void set_module(Low::Core::Scripting::Module p_Value);

        Low::Util::List<Low::Util::Serial::Node> &
        get_annotations() const;

        Low::Util::String get_declaration() const;
        void set_declaration(Low::Util::String p_Value);
        void set_declaration(const char *p_Value);

        Low::Util::Name get_name() const;
        void set_name(Low::Util::Name p_Value);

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
        template <typename... TArgs> bool call(TArgs &&...p_Args);
        template <typename TReturn, typename... TArgs>
        bool call_get_return(TReturn *p_ReturnValue,
                             TArgs &&...p_Args);
        // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
      };

      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE
      template <typename... TArgs>
      bool Function::call(TArgs &&...p_Args)
      {
        return call_function(get_module(), get_declaration().c_str(),
                             std::forward<TArgs>(p_Args)...);
      }

      template <typename TReturn, typename... TArgs>
      bool Function::call_get_return(TReturn *p_ReturnValue,
                                     TArgs &&...p_Args)
      {
        return call_function_get_return(
            get_module(), get_declaration().c_str(), p_ReturnValue,
            std::forward<TArgs>(p_Args)...);
      }
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    } // namespace Scripting
  }   // namespace Core
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE
namespace Low {
  namespace Core {
    typedef Scripting::Function ScriptFunction;
  }
} // namespace Low
  // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
