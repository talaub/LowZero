#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
    struct Pipeline;
    struct ShaderDefine
    {
      Util::Name name;
      Util::String value;
    };
    struct ShaderSource;
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_RENDERER2_API ShaderVariant : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        uint64_t source_handle;
        Low::Util::String entry_point;
        Low::Util::String compiled_path;
        Low::Util::List<uint64_t> dependent_pipelines;
        Low::Util::List<Low::Renderer::ShaderDefine> defines;
        uint64_t key_hash;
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
      static Low::Util::List<ShaderVariant> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

    private:
      static ShaderVariant make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);

    public:
      explicit ShaderVariant(const ShaderVariant &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      ShaderVariant(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      ShaderVariant() : Low::Util::Handle()
      {
      }
      ShaderVariant(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      ShaderVariant &operator=(const ShaderVariant &) = default;
      ShaderVariant &operator=(ShaderVariant &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static ShaderVariant *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static ShaderVariant create_handle_by_index(u32 p_Index);

      static ShaderVariant find_by_index(uint32_t p_Index);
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

      ShaderVariant duplicate(Low::Util::Name p_Name) const;
      static ShaderVariant duplicate(ShaderVariant p_Handle,
                                     Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static ShaderVariant find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        ShaderVariant l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        ShaderVariant l_ShaderVariant = p_Handle.get_id();
        l_ShaderVariant.destroy();
      }

      uint64_t get_source_handle() const;

      Low::Util::String get_entry_point() const;
      void set_entry_point(Low::Util::String p_Value);
      void set_entry_point(const char *p_Value);

      Low::Util::String get_compiled_path() const;
      void set_compiled_path(Low::Util::String p_Value);
      void set_compiled_path(const char *p_Value);

      Low::Util::List<uint64_t> &get_dependent_pipelines() const;
      void
      set_dependent_pipelines(Low::Util::List<uint64_t> &p_Value);

      Low::Util::List<Low::Renderer::ShaderDefine> &
      get_defines() const;

      uint64_t get_key_hash() const;

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      static ShaderVariant
      get_empty_from_path(Low::Util::String p_Path);
      static Low::Renderer::ShaderVariant
      make_or_get(Low::Renderer::ShaderSource p_Source,
                  Low::Util::String p_EntryPoint,
                  Low::Util::List<ShaderDefine> &p_Defines);
      static Low::Renderer::ShaderVariant
      make_or_get_from_path(Low::Util::String p_Path,
                            Low::Util::String p_EntryPoint,
                            Low::Util::List<ShaderDefine> &p_Defines);
      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();
      void set_source_handle(uint64_t p_Value);
      void set_defines(
          Low::Util::List<Low::Renderer::ShaderDefine> &p_Value);
      void set_key_hash(uint64_t p_Value);
      static ShaderVariant make(Util::Name p_Name,
                                ShaderSource p_Source);

      void set_define(Low::Util::Name p_Name,
                      const Low::Util::String p_Value);

      static ShaderVariant make_from_path(Low::Util::String p_Path,
                                          Low::Util::Name p_Name);

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE
      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE
// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
