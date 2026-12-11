#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE

#include <imgui.h>
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
    enum class TextureFormatCategory
    {
      Float,
      Uint,
      Int
    };

    enum class SamplerType : u32
    {
      NearestRepeat = 0,
      LinearRepeatNoMip = 1,
      LinearClampNoMip = 2,
      LinearRepeatMip = 3,
      LinearClampMip = 4,
    };

    enum class DirtyTextureType
    {
      Modified,
      Deleted
    };

    struct DirtyTextureEntry
    {
      DirtyTextureType type;
      u64 gpuTextureId;
      u64 bindless_index;
      TextureFormatCategory format_category;
    };
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_RENDERER2_API GpuTexture : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        uint32_t bindless_index;
        TextureFormatCategory format_category;
        uint64_t data_handle;
        uint64_t texture_handle;
        ImTextureID imgui_texture_id;
        uint32_t sampler_index;
        uint8_t full_mip_count;
        Low::Util::List<uint8_t> loaded_mips;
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
      static Low::Util::List<GpuTexture> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

      static GpuTexture make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);
      explicit GpuTexture(const GpuTexture &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      GpuTexture(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      GpuTexture() : Low::Util::Handle()
      {
      }
      GpuTexture(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      GpuTexture &operator=(const GpuTexture &) = default;
      GpuTexture &operator=(GpuTexture &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static GpuTexture *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static GpuTexture create_handle_by_index(u32 p_Index);

      static GpuTexture find_by_index(uint32_t p_Index);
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

      GpuTexture duplicate(Low::Util::Name p_Name) const;
      static GpuTexture duplicate(GpuTexture p_Handle,
                                  Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static GpuTexture find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        GpuTexture l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        GpuTexture l_GpuTexture = p_Handle.get_id();
        l_GpuTexture.destroy();
      }

      uint32_t get_bindless_index() const;
      void set_bindless_index(uint32_t p_Value);

      TextureFormatCategory get_format_category() const;
      void set_format_category(TextureFormatCategory p_Value);

      uint64_t get_data_handle() const;
      void set_data_handle(uint64_t p_Value);

      uint64_t get_texture_handle() const;
      void set_texture_handle(uint64_t p_Value);

      ImTextureID get_imgui_texture_id() const;
      void set_imgui_texture_id(ImTextureID p_Value);

      uint32_t get_sampler_index() const;
      void set_sampler_index(uint32_t p_Value);

      uint8_t get_full_mip_count() const;
      void set_full_mip_count(uint8_t p_Value);

      Low::Util::List<uint8_t> &loaded_mips() const;

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      static GpuTexture make(Low::Util::Name p_Name,
                             TextureFormatCategory p_FormatCategory);
      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();
      void set_loaded_mips(Low::Util::List<uint8_t> &p_Value);

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE

    public:
      static Low::Util::List<Low::Renderer::DirtyTextureEntry>
          ms_Dirty;
      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
