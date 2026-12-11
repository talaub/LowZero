#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE
#include "LowRendererSkeletonState.h"
#include "LowRendererSkeletonResource.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
    struct SkeletonBone
    {
      Util::Name name;
      i32 parent_index;
      Math::Matrix4x4 local_bind_transform;
      Math::Matrix4x4 global_bind_transform;
      Math::Matrix4x4 inverse_bind_matrix;
    };
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_RENDERER2_API Skeleton : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        Low::Renderer::SkeletonState state;
        Low::Renderer::SkeletonResource resource;
        Util::List<SkeletonBone> bones;
        Util::Map<Util::Name, uint32_t> bone_map;
        uint32_t bone_count;
        Low::Util::Set<u64> references;
        Low::Util::UniqueId unique_id;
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
      static Low::Util::List<Skeleton> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

      static Skeleton make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);
      static Skeleton make(Low::Util::Name p_Name,
                           Low::Util::UniqueId p_UniqueId);
      explicit Skeleton(const Skeleton &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      Skeleton(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      Skeleton() : Low::Util::Handle()
      {
      }
      Skeleton(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      Skeleton &operator=(const Skeleton &) = default;
      Skeleton &operator=(Skeleton &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static Skeleton *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static Skeleton create_handle_by_index(u32 p_Index);

      static Skeleton find_by_index(uint32_t p_Index);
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

      void reference(const u64 p_Id);
      void dereference(const u64 p_Id);
      u32 references() const;
      bool is_referenced() const;

      static uint32_t get_capacity();

      void serialize(Low::Util::Serial::Node &p_Node) const;

      Skeleton duplicate(Low::Util::Name p_Name) const;
      static Skeleton duplicate(Skeleton p_Handle,
                                Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static Skeleton find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        Skeleton l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        Skeleton l_Skeleton = p_Handle.get_id();
        l_Skeleton.destroy();
      }

      Low::Renderer::SkeletonState get_state() const;
      void set_state(Low::Renderer::SkeletonState p_Value);

      Low::Renderer::SkeletonResource get_resource() const;
      void set_resource(Low::Renderer::SkeletonResource p_Value);

      Util::List<SkeletonBone> &get_bones() const;

      Util::Map<Util::Name, uint32_t> &get_bone_map() const;

      uint32_t get_bone_count() const;

      Low::Util::UniqueId get_unique_id() const;

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      static Skeleton make_from_resource_config(
          const SkeletonResourceConfig &p_Config);
      const SkeletonBone &find_bone_by_name(Util::Name p_Name);
      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();
      void set_bone_count(uint32_t p_Value);
      Low::Util::Set<u64> &get_references() const;
      void set_unique_id(Low::Util::UniqueId p_Value);

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE
      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE
// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
