#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE

#include "LowRendererGpuSubmesh.h"
#include "LowRendererMaterial.h"
#include "LowRendererRenderObject.h"
#include "LowRendererSkinningCommand.h"
#include "LowRendererGlobals.h"
#include "LowRendererSkeletalRenderObject.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

    struct RenderScene;
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_RENDERER2_API DrawCommand : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        Low::Math::Matrix4x4 world_transform;
        Low::Renderer::GpuSubmesh submesh;
        uint32_t slot;
        Low::Util::Handle render_object_handle;
        Low::Renderer::Material material;
        bool uploaded;
        uint64_t render_scene_handle;
        uint32_t object_id;
        SkinningCommand skinning_command;
        Math::Vector4 additional_fields;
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
      static Low::Util::List<DrawCommand> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

    private:
      static DrawCommand make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);

    public:
      explicit DrawCommand(const DrawCommand &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      DrawCommand(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      DrawCommand() : Low::Util::Handle()
      {
      }
      DrawCommand(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      DrawCommand &operator=(const DrawCommand &) = default;
      DrawCommand &operator=(DrawCommand &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static DrawCommand *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static DrawCommand create_handle_by_index(u32 p_Index);

      static DrawCommand find_by_index(uint32_t p_Index);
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

      DrawCommand duplicate(Low::Util::Name p_Name) const;
      static DrawCommand duplicate(DrawCommand p_Handle,
                                   Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static DrawCommand find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        DrawCommand l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        DrawCommand l_DrawCommand = p_Handle.get_id();
        l_DrawCommand.destroy();
      }

      Low::Math::Matrix4x4 &get_world_transform() const;
      void set_world_transform(Low::Math::Matrix4x4 &p_Value);

      Low::Renderer::GpuSubmesh get_submesh() const;

      uint32_t get_slot() const;
      void set_slot(uint32_t p_Value);

      Low::Util::Handle get_render_object_handle() const;

      Low::Renderer::Material get_material() const;
      void set_material(Low::Renderer::Material p_Value);

      bool is_uploaded() const;
      void set_uploaded(bool p_Value);
      void toggle_uploaded();

      uint64_t get_render_scene_handle() const;
      void set_render_scene_handle(uint64_t p_Value);

      uint32_t get_object_id() const;
      void set_object_id(uint32_t p_Value);

      SkinningCommand get_skinning_command() const;
      void set_skinning_command(SkinningCommand p_Value);

      Math::Vector4 get_additional_fields() const;
      void set_additional_fields(Math::Vector4 p_Value);

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      static DrawCommand
      make(Low::Util::Handle p_RenderObject,
           Low::Renderer::RenderScene p_RenderScene,
           Low::Renderer::GpuSubmesh p_Submesh);
      uint64_t get_sort_index() const;
      VertexBuffer get_active_vertex_buffer() const;
      uint64_t get_active_vertex_offset() const;
      bool has_static_render_object() const;
      bool has_skeletal_render_object() const;
      RenderObject get_static_render_object() const;
      SkeletalRenderObject get_skeletal_render_object() const;
      bool has_any_dirty_render_object() const;
      bool has_any_render_object() const;
      Mesh get_any_render_object_mesh() const;
      Material get_any_render_object_material() const;
      Util::Name get_any_render_object_name() const;
      bool is_any_render_object_uploaded() const;
      void mark_any_render_object_dirty();
      uint64_t
      get_any_render_object_last_uploaded_mesh_gpu_id() const;
      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();
      void set_submesh(Low::Renderer::GpuSubmesh p_Value);
      void set_render_object_handle(Low::Util::Handle p_Value);

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE

    public:
      static Low::Util::Set<Low::Renderer::DrawCommand> ms_Dirty;
      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
