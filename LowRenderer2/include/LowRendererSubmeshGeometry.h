#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE

#include "LowRendererMeshState.h"
#include "LowUtilResource.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_RENDERER2_API SubmeshGeometry
        : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        MeshState state;
        uint32_t vertex_count;
        uint32_t index_count;
        Low::Util::List<Low::Util::Resource::Vertex> vertices;
        Low::Util::List<uint32_t> indices;
        Low::Math::Matrix4x4 transform;
        Low::Math::Matrix4x4 parent_transform;
        Low::Math::Matrix4x4 local_transform;
        Low::Math::AABB aabb;
        Low::Math::Sphere bounding_sphere;
        Low::Util::List<Low::Util::Resource::BoneVertexWeight>
            bone_weights;
        int32_t node_index;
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
      static Low::Util::List<SubmeshGeometry> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

      static SubmeshGeometry make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);
      explicit SubmeshGeometry(const SubmeshGeometry &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      SubmeshGeometry(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      SubmeshGeometry() : Low::Util::Handle()
      {
      }
      SubmeshGeometry(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      SubmeshGeometry &operator=(const SubmeshGeometry &) = default;
      SubmeshGeometry &
      operator=(SubmeshGeometry &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static SubmeshGeometry *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static SubmeshGeometry create_handle_by_index(u32 p_Index);

      static SubmeshGeometry find_by_index(uint32_t p_Index);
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

      SubmeshGeometry duplicate(Low::Util::Name p_Name) const;
      static SubmeshGeometry duplicate(SubmeshGeometry p_Handle,
                                       Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static SubmeshGeometry find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        SubmeshGeometry l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        SubmeshGeometry l_SubmeshGeometry = p_Handle.get_id();
        l_SubmeshGeometry.destroy();
      }

      MeshState get_state() const;
      void set_state(MeshState p_Value);

      uint32_t get_vertex_count() const;
      void set_vertex_count(uint32_t p_Value);

      uint32_t get_index_count() const;
      void set_index_count(uint32_t p_Value);

      Low::Util::List<Low::Util::Resource::Vertex> &
      get_vertices() const;
      void set_vertices(
          Low::Util::List<Low::Util::Resource::Vertex> &p_Value);

      Low::Util::List<uint32_t> &get_indices() const;
      void set_indices(Low::Util::List<uint32_t> &p_Value);

      Low::Math::Matrix4x4 &get_transform() const;
      void set_transform(Low::Math::Matrix4x4 &p_Value);

      Low::Math::Matrix4x4 &get_parent_transform() const;
      void set_parent_transform(Low::Math::Matrix4x4 &p_Value);

      Low::Math::Matrix4x4 &get_local_transform() const;
      void set_local_transform(Low::Math::Matrix4x4 &p_Value);

      Low::Math::AABB &get_aabb() const;
      void set_aabb(Low::Math::AABB &p_Value);

      Low::Math::Sphere &get_bounding_sphere() const;
      void set_bounding_sphere(Low::Math::Sphere &p_Value);

      Low::Util::List<Low::Util::Resource::BoneVertexWeight> &
      get_bone_weights() const;
      void set_bone_weights(
          Low::Util::List<Low::Util::Resource::BoneVertexWeight>
              &p_Value);

      int32_t get_node_index() const;
      void set_node_index(int32_t p_Value);

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE

      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
