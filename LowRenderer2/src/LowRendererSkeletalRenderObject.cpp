#include "LowRendererSkeletalRenderObject.h"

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
#include "LowRendererRenderScene.h"
#include "LowRendererDrawCommand.h"
#include "LowRendererVulkan.h"
#include "LowRendererMeshInstanceNode.h"
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Renderer {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
    Low::Util::Set<Low::Renderer::SkeletalRenderObject>
        Low::Renderer::SkeletalRenderObject::ms_Dirty;
    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    u16 SkeletalRenderObject::ms_TypeId = 0;
    const Low::Util::TypeIdentifier
        SkeletalRenderObject::IDENTIFIER(LOW_NAME(509652687),
                                         LOW_NAME(3641430542));
    uint32_t SkeletalRenderObject::ms_Capacity = 0u;
    uint32_t SkeletalRenderObject::ms_PageSize = 0u;
    Low::Util::List<SkeletalRenderObject>
        SkeletalRenderObject::ms_LivingInstances;
    Low::Util::List<Low::Util::Instances::Page *>
        SkeletalRenderObject::ms_Pages;

    Low::Util::Handle
    SkeletalRenderObject::_make(Low::Util::Name p_Name)
    {
      return make(p_Name).get_id();
    }

    SkeletalRenderObject
    SkeletalRenderObject::make(Low::Util::Name p_Name)
    {
      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      uint32_t l_Index = create_instance(l_PageIndex, l_SlotIndex);

      SkeletalRenderObject l_Handle;
      l_Handle.m_Data.m_Index = l_Index;
      l_Handle.m_Data.m_Generation =
          ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
      l_Handle.m_Data.m_Type = SkeletalRenderObject::ms_TypeId;

      new (ACCESSOR_TYPE_SOA_PTR(
          l_Handle, SkeletalRenderObject, world_transform,
          Low::Math::Matrix4x4)) Low::Math::Matrix4x4();
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, SkeletalRenderObject, mesh,
                                 Low::Renderer::Mesh))
          Low::Renderer::Mesh();
      ACCESSOR_TYPE_SOA(l_Handle, SkeletalRenderObject, uploaded,
                        bool) = false;
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, SkeletalRenderObject,
                                 material, Low::Renderer::Material))
          Low::Renderer::Material();
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, SkeletalRenderObject,
                                 draw_commands,
                                 Low::Util::List<DrawCommand>))
          Low::Util::List<DrawCommand>();
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, SkeletalRenderObject,
                                 skinning_instance, SkinningInstance))
          SkinningInstance();
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, SkeletalRenderObject,
                                 nodes,
                                 Low::Util::List<MeshInstanceNode>))
          Low::Util::List<MeshInstanceNode>();
      ACCESSOR_TYPE_SOA(l_Handle, SkeletalRenderObject, dirty, bool) =
          false;
      ACCESSOR_TYPE_SOA(l_Handle, SkeletalRenderObject, name,
                        Low::Util::Name) = Low::Util::Name(0u);

      l_Handle.set_name(p_Name);

      ms_LivingInstances.push_back(l_Handle);

      // LOW_CODEGEN:BEGIN:CUSTOM:MAKE
      l_Handle.set_dirty(true);
      l_Handle.set_uploaded(false);
      l_Handle.set_object_id(LOW_UINT32_MAX);
      // LOW_CODEGEN::END::CUSTOM:MAKE

      return l_Handle;
    }

    void SkeletalRenderObject::destroy()
    {
      LOW_ASSERT(is_alive(), "Cannot destroy dead object");

      {
        // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY
        for (auto it = get_draw_commands().begin();
             it != get_draw_commands().end(); ++it) {
          if (it->is_alive()) {
            it->destroy();
          }
        }

        get_draw_commands().clear();

        if (get_mesh().is_alive()) {
          get_mesh().dereference(get_id());
        }
        if (get_material().is_alive()) {
          get_material().dereference(get_id());
        }

        if (is_uploaded()) {
          Vulkan::Global::get_drawcommand_buffer().free(
              get_slot(), get_draw_commands().size());
        }

        for (MeshInstanceNode i_Node : get_nodes()) {
          if (i_Node.is_alive()) {
            i_Node.destroy();
          }
        }

        get_nodes().clear();
        // LOW_CODEGEN::END::CUSTOM:DESTROY
      }

      broadcast_observable(OBSERVABLE_DESTROY);

      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      _LOW_ASSERT(
          get_page_for_index(get_index(), l_PageIndex, l_SlotIndex));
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

    void SkeletalRenderObject::initialize()
    {
      const Low::Util::TypeIdentifier l_IdentifierNames(
          N(LowRenderer2), N(SkeletalRenderObject));

      // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE
      // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

      ms_Capacity = Low::Util::Config::get_capacity(
          N(LowRenderer2), N(SkeletalRenderObject));

      ms_PageSize = Low::Math::Util::clamp(
          Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
      {
        u32 l_Capacity = 0u;
        while (l_Capacity < ms_Capacity) {
          Low::Util::Instances::Page *i_Page =
              new Low::Util::Instances::Page;
          Low::Util::Instances::initialize_page(
              i_Page, SkeletalRenderObject::Data::get_size(),
              ms_PageSize);
          ms_Pages.push_back(i_Page);
          l_Capacity += ms_PageSize;
        }
        ms_Capacity = l_Capacity;
      }

      Low::Util::RTTI::TypeInfo l_TypeInfo;
      l_TypeInfo.name = N(SkeletalRenderObject);
      l_TypeInfo.typeId = ms_TypeId;
      l_TypeInfo.get_capacity = &get_capacity;
      l_TypeInfo.is_alive = &SkeletalRenderObject::is_alive;
      l_TypeInfo.destroy = &SkeletalRenderObject::destroy;
      l_TypeInfo.serialize = &SkeletalRenderObject::serialize;
      l_TypeInfo.deserialize = &SkeletalRenderObject::deserialize;
      l_TypeInfo.find_by_index =
          &SkeletalRenderObject::_find_by_index;
      l_TypeInfo.notify = &SkeletalRenderObject::_notify;
      l_TypeInfo.post_load = nullptr;
      l_TypeInfo.find_by_name = &SkeletalRenderObject::_find_by_name;
      l_TypeInfo.make_component = nullptr;
      l_TypeInfo.make_default = &SkeletalRenderObject::_make;
      l_TypeInfo.duplicate_default =
          &SkeletalRenderObject::_duplicate;
      l_TypeInfo.duplicate_component = nullptr;
      l_TypeInfo.get_living_instances =
          reinterpret_cast<Low::Util::RTTI::LivingInstancesGetter>(
              &SkeletalRenderObject::living_instances);
      l_TypeInfo.get_living_count =
          &SkeletalRenderObject::living_count;
      l_TypeInfo.component = false;
      l_TypeInfo.uiComponent = false;
      {
        // Property: world_transform
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(world_transform);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, world_transform);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::world_transform);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UNKNOWN;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_world_transform();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, world_transform,
              Low::Math::Matrix4x4);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_world_transform(
              *(Low::Math::Matrix4x4 *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((Low::Math::Matrix4x4 *)p_Data) =
              l_Handle.get_world_transform();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: world_transform
      }
      {
        // Property: mesh
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(mesh);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, mesh);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::mesh);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_PropertyInfo.handleType = Low::Renderer::Mesh::IDENTIFIER;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_mesh();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, mesh,
              Low::Renderer::Mesh);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((Low::Renderer::Mesh *)p_Data) = l_Handle.get_mesh();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: mesh
      }
      {
        // Property: last_uploaded_mesh_gpu_id
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(last_uploaded_mesh_gpu_id);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset = offsetof(
            SkeletalRenderObject::Data, last_uploaded_mesh_gpu_id);
        l_PropertyInfo.size = sizeof(
            SkeletalRenderObject::Data::last_uploaded_mesh_gpu_id);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_last_uploaded_mesh_gpu_id();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject,
              last_uploaded_mesh_gpu_id, uint64_t);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_last_uploaded_mesh_gpu_id(*(uint64_t *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((uint64_t *)p_Data) =
              l_Handle.get_last_uploaded_mesh_gpu_id();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: last_uploaded_mesh_gpu_id
      }
      {
        // Property: uploaded
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(uploaded);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, uploaded);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::uploaded);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.is_uploaded();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, uploaded, bool);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_uploaded(*(bool *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((bool *)p_Data) = l_Handle.is_uploaded();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: uploaded
      }
      {
        // Property: slot
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(slot);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, slot);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::slot);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT32;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_slot();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, slot, uint32_t);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_slot(*(uint32_t *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((uint32_t *)p_Data) = l_Handle.get_slot();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: slot
      }
      {
        // Property: render_scene_handle
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(render_scene_handle);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, render_scene_handle);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::render_scene_handle);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_render_scene_handle();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, render_scene_handle,
              uint64_t);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((uint64_t *)p_Data) = l_Handle.get_render_scene_handle();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: render_scene_handle
      }
      {
        // Property: material
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(material);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, material);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::material);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_PropertyInfo.handleType =
            Low::Renderer::Material::IDENTIFIER;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_material();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, material,
              Low::Renderer::Material);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_material(*(Low::Renderer::Material *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((Low::Renderer::Material *)p_Data) =
              l_Handle.get_material();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: material
      }
      {
        // Property: draw_commands
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(draw_commands);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, draw_commands);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::draw_commands);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::LIST;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UNKNOWN;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_draw_commands();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, draw_commands,
              Low::Util::List<DrawCommand>);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((void **)p_Data) = &l_Handle.get_draw_commands();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: draw_commands
      }
      {
        // Property: object_id
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(object_id);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, object_id);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::object_id);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT32;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_object_id();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, object_id, uint32_t);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_object_id(*(uint32_t *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((uint32_t *)p_Data) = l_Handle.get_object_id();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: object_id
      }
      {
        // Property: skinning_instance
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(skinning_instance);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, skinning_instance);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::skinning_instance);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_PropertyInfo.handleType = SkinningInstance::IDENTIFIER;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_skinning_instance();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, skinning_instance,
              SkinningInstance);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_skinning_instance(*(SkinningInstance *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((SkinningInstance *)p_Data) =
              l_Handle.get_skinning_instance();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: skinning_instance
      }
      {
        // Property: nodes
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(nodes);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, nodes);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::nodes);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::LIST;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UNKNOWN;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_nodes();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, nodes,
              Low::Util::List<MeshInstanceNode>);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((void **)p_Data) = &l_Handle.get_nodes();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: nodes
      }
      {
        // Property: dirty
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(dirty);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, dirty);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::dirty);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.is_dirty();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, dirty, bool);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_dirty(*(bool *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((bool *)p_Data) = l_Handle.is_dirty();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: dirty
      }
      {
        // Property: name
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(name);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(SkeletalRenderObject::Data, name);
        l_PropertyInfo.size =
            sizeof(SkeletalRenderObject::Data::name);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::NAME;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.get_name();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, SkeletalRenderObject, name, Low::Util::Name);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          l_Handle.set_name(*(Low::Util::Name *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          SkeletalRenderObject l_Handle = p_Handle.get_id();
          *((Low::Util::Name *)p_Data) = l_Handle.get_name();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: name
      }
      {
        // Function: make
        Low::Util::RTTI::FunctionInfo l_FunctionInfo;
        l_FunctionInfo.name = N(make);
        l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_FunctionInfo.handleType = SkeletalRenderObject::type_id();
        {
          Low::Util::RTTI::ParameterInfo l_ParameterInfo;
          l_ParameterInfo.name = N(p_RenderScene);
          l_ParameterInfo.type =
              Low::Util::RTTI::PropertyType::HANDLE;
          l_ParameterInfo.handleType = RenderScene::type_id();
          l_FunctionInfo.parameters.push_back(l_ParameterInfo);
        }
        {
          Low::Util::RTTI::ParameterInfo l_ParameterInfo;
          l_ParameterInfo.name = N(p_Mesh);
          l_ParameterInfo.type =
              Low::Util::RTTI::PropertyType::HANDLE;
          l_ParameterInfo.handleType = Low::Renderer::Mesh::type_id();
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

    void SkeletalRenderObject::cleanup()
    {
      Low::Util::List<SkeletalRenderObject> l_Instances =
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
    SkeletalRenderObject::_find_by_index(uint32_t p_Index)
    {
      return find_by_index(p_Index).get_id();
    }

    SkeletalRenderObject
    SkeletalRenderObject::find_by_index(uint32_t p_Index)
    {
      LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

      SkeletalRenderObject l_Handle;
      l_Handle.m_Data.m_Index = p_Index;
      l_Handle.m_Data.m_Type = SkeletalRenderObject::ms_TypeId;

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

    SkeletalRenderObject
    SkeletalRenderObject::create_handle_by_index(u32 p_Index)
    {
      if (p_Index < get_capacity()) {
        return find_by_index(p_Index);
      }

      SkeletalRenderObject l_Handle;
      l_Handle.m_Data.m_Index = p_Index;
      l_Handle.m_Data.m_Generation = 0;
      l_Handle.m_Data.m_Type = SkeletalRenderObject::ms_TypeId;

      return l_Handle;
    }

    bool SkeletalRenderObject::is_alive() const
    {
      if (m_Data.m_Type != SkeletalRenderObject::ms_TypeId) {
        return false;
      }
      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      if (!get_page_for_index(get_index(), l_PageIndex,
                              l_SlotIndex)) {
        return false;
      }
      Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
      return m_Data.m_Type == SkeletalRenderObject::ms_TypeId &&
             l_Page->slots[l_SlotIndex].m_Occupied &&
             l_Page->slots[l_SlotIndex].m_Generation ==
                 m_Data.m_Generation;
    }

    uint32_t SkeletalRenderObject::get_capacity()
    {
      return ms_Capacity;
    }

    Low::Util::Handle
    SkeletalRenderObject::_find_by_name(Low::Util::Name p_Name)
    {
      return find_by_name(p_Name).get_id();
    }

    SkeletalRenderObject
    SkeletalRenderObject::find_by_name(Low::Util::Name p_Name)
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

    SkeletalRenderObject
    SkeletalRenderObject::duplicate(Low::Util::Name p_Name) const
    {
      _LOW_ASSERT(is_alive());

      SkeletalRenderObject l_Handle = make(p_Name);
      l_Handle.set_world_transform(get_world_transform());
      if (get_mesh().is_alive()) {
        l_Handle.set_mesh(get_mesh());
      }
      l_Handle.set_last_uploaded_mesh_gpu_id(
          get_last_uploaded_mesh_gpu_id());
      l_Handle.set_uploaded(is_uploaded());
      l_Handle.set_slot(get_slot());
      l_Handle.set_render_scene_handle(get_render_scene_handle());
      if (get_material().is_alive()) {
        l_Handle.set_material(get_material());
      }
      l_Handle.set_object_id(get_object_id());
      if (get_skinning_instance().is_alive()) {
        l_Handle.set_skinning_instance(get_skinning_instance());
      }
      l_Handle.set_dirty(is_dirty());

      // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE
      // LOW_CODEGEN::END::CUSTOM:DUPLICATE

      return l_Handle;
    }

    SkeletalRenderObject
    SkeletalRenderObject::duplicate(SkeletalRenderObject p_Handle,
                                    Low::Util::Name p_Name)
    {
      return p_Handle.duplicate(p_Name);
    }

    Low::Util::Handle
    SkeletalRenderObject::_duplicate(Low::Util::Handle p_Handle,
                                     Low::Util::Name p_Name)
    {
      SkeletalRenderObject l_SkeletalRenderObject = p_Handle.get_id();
      return l_SkeletalRenderObject.duplicate(p_Name);
    }

    void SkeletalRenderObject::serialize(
        Low::Util::Serial::Node &p_Node) const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER
      // LOW_CODEGEN::END::CUSTOM:SERIALIZER
    }

    void
    SkeletalRenderObject::serialize(Low::Util::Handle p_Handle,
                                    Low::Util::Serial::Node &p_Node)
    {
      SkeletalRenderObject l_SkeletalRenderObject = p_Handle.get_id();
      l_SkeletalRenderObject.serialize(p_Node);
    }

    Low::Util::Handle
    SkeletalRenderObject::deserialize(Low::Util::Serial::Node &p_Node,
                                      Low::Util::Handle p_Creator)
    {

      // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER
      return Util::Handle::DEAD;
      // LOW_CODEGEN::END::CUSTOM:DESERIALIZER
    }

    void SkeletalRenderObject::broadcast_observable(
        Low::Util::Name p_Observable) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      Low::Util::notify(l_Key);
    }

    u64 SkeletalRenderObject::observe(
        Low::Util::Name p_Observable,
        Low::Util::Function<void(Low::Util::Handle, Low::Util::Name)>
            p_Observer) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      return Low::Util::observe(l_Key, p_Observer);
    }

    u64
    SkeletalRenderObject::observe(Low::Util::Name p_Observable,
                                  Low::Util::Handle p_Observer) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      return Low::Util::observe(l_Key, p_Observer);
    }

    void SkeletalRenderObject::notify(Low::Util::Handle p_Observed,
                                      Low::Util::Name p_Observable)
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY
      // LOW_CODEGEN::END::CUSTOM:NOTIFY
    }

    void SkeletalRenderObject::_notify(Low::Util::Handle p_Observer,
                                       Low::Util::Handle p_Observed,
                                       Low::Util::Name p_Observable)
    {
      SkeletalRenderObject l_SkeletalRenderObject =
          p_Observer.get_id();
      l_SkeletalRenderObject.notify(p_Observed, p_Observable);
    }

    Low::Math::Matrix4x4 &
    SkeletalRenderObject::get_world_transform() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_world_transform
      // LOW_CODEGEN::END::CUSTOM:GETTER_world_transform

      return TYPE_SOA(SkeletalRenderObject, world_transform,
                      Low::Math::Matrix4x4);
    }
    void SkeletalRenderObject::set_world_transform(
        Low::Math::Matrix4x4 &p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_world_transform
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_world_transform

      if (get_world_transform() != p_Value) {
        // Set dirty flags
        mark_dirty();

        // Set new value
        TYPE_SOA(SkeletalRenderObject, world_transform,
                 Low::Math::Matrix4x4) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_world_transform
        ms_Dirty.insert(get_id());
        // LOW_CODEGEN::END::CUSTOM:SETTER_world_transform

        broadcast_observable(N(world_transform));
      }
    }

    Low::Renderer::Mesh SkeletalRenderObject::get_mesh() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_mesh
      // LOW_CODEGEN::END::CUSTOM:GETTER_mesh

      return TYPE_SOA(SkeletalRenderObject, mesh,
                      Low::Renderer::Mesh);
    }
    void SkeletalRenderObject::set_mesh(Low::Renderer::Mesh p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_mesh
      if (get_mesh().is_alive()) {
        get_mesh().dereference(get_id());
      }
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_mesh

      // Set new value
      TYPE_SOA(SkeletalRenderObject, mesh, Low::Renderer::Mesh) =
          p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_mesh
      if (p_Value.is_alive()) {
        p_Value.reference(get_id());
      }
      // LOW_CODEGEN::END::CUSTOM:SETTER_mesh

      broadcast_observable(N(mesh));
    }

    uint64_t
    SkeletalRenderObject::get_last_uploaded_mesh_gpu_id() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_last_uploaded_mesh_gpu_id
      // LOW_CODEGEN::END::CUSTOM:GETTER_last_uploaded_mesh_gpu_id

      return TYPE_SOA(SkeletalRenderObject, last_uploaded_mesh_gpu_id,
                      uint64_t);
    }
    void SkeletalRenderObject::set_last_uploaded_mesh_gpu_id(
        uint64_t p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_last_uploaded_mesh_gpu_id
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_last_uploaded_mesh_gpu_id

      // Set new value
      TYPE_SOA(SkeletalRenderObject, last_uploaded_mesh_gpu_id,
               uint64_t) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_last_uploaded_mesh_gpu_id
      // LOW_CODEGEN::END::CUSTOM:SETTER_last_uploaded_mesh_gpu_id

      broadcast_observable(N(last_uploaded_mesh_gpu_id));
    }

    bool SkeletalRenderObject::is_uploaded() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_uploaded
      // LOW_CODEGEN::END::CUSTOM:GETTER_uploaded

      return TYPE_SOA(SkeletalRenderObject, uploaded, bool);
    }
    void SkeletalRenderObject::toggle_uploaded()
    {
      set_uploaded(!is_uploaded());
    }

    void SkeletalRenderObject::set_uploaded(bool p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_uploaded
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_uploaded

      // Set new value
      TYPE_SOA(SkeletalRenderObject, uploaded, bool) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_uploaded
      // LOW_CODEGEN::END::CUSTOM:SETTER_uploaded

      broadcast_observable(N(uploaded));
    }

    uint32_t SkeletalRenderObject::get_slot() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_slot
      // LOW_CODEGEN::END::CUSTOM:GETTER_slot

      return TYPE_SOA(SkeletalRenderObject, slot, uint32_t);
    }
    void SkeletalRenderObject::set_slot(uint32_t p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_slot
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_slot

      // Set new value
      TYPE_SOA(SkeletalRenderObject, slot, uint32_t) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_slot
      // LOW_CODEGEN::END::CUSTOM:SETTER_slot

      broadcast_observable(N(slot));
    }

    uint64_t SkeletalRenderObject::get_render_scene_handle() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_render_scene_handle
      // LOW_CODEGEN::END::CUSTOM:GETTER_render_scene_handle

      return TYPE_SOA(SkeletalRenderObject, render_scene_handle,
                      uint64_t);
    }
    void
    SkeletalRenderObject::set_render_scene_handle(uint64_t p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_render_scene_handle
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_render_scene_handle

      // Set new value
      TYPE_SOA(SkeletalRenderObject, render_scene_handle, uint64_t) =
          p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_render_scene_handle
      // LOW_CODEGEN::END::CUSTOM:SETTER_render_scene_handle

      broadcast_observable(N(render_scene_handle));
    }

    Low::Renderer::Material SkeletalRenderObject::get_material() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_material
      // LOW_CODEGEN::END::CUSTOM:GETTER_material

      return TYPE_SOA(SkeletalRenderObject, material,
                      Low::Renderer::Material);
    }
    void SkeletalRenderObject::set_material(
        Low::Renderer::Material p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_material
      Material l_OldMaterial = get_material();
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_material

      if (get_material() != p_Value) {
        // Set dirty flags
        mark_dirty();

        // Set new value
        TYPE_SOA(SkeletalRenderObject, material,
                 Low::Renderer::Material) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_material
        if (l_OldMaterial.is_alive()) {
          l_OldMaterial.dereference(get_id());
        }
        if (get_material().is_alive()) {
          get_material().reference(get_id());
        }
        ms_Dirty.insert(get_id());
        // LOW_CODEGEN::END::CUSTOM:SETTER_material

        broadcast_observable(N(material));
      }
    }

    Low::Util::List<DrawCommand> &
    SkeletalRenderObject::get_draw_commands() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_draw_commands
      // LOW_CODEGEN::END::CUSTOM:GETTER_draw_commands

      return TYPE_SOA(SkeletalRenderObject, draw_commands,
                      Low::Util::List<DrawCommand>);
    }

    uint32_t SkeletalRenderObject::get_object_id() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_object_id
      // LOW_CODEGEN::END::CUSTOM:GETTER_object_id

      return TYPE_SOA(SkeletalRenderObject, object_id, uint32_t);
    }
    void SkeletalRenderObject::set_object_id(uint32_t p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_object_id
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_object_id

      if (get_object_id() != p_Value) {
        // Set dirty flags
        mark_dirty();

        // Set new value
        TYPE_SOA(SkeletalRenderObject, object_id, uint32_t) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_object_id
        // LOW_CODEGEN::END::CUSTOM:SETTER_object_id

        broadcast_observable(N(object_id));
      }
    }

    SkinningInstance
    SkeletalRenderObject::get_skinning_instance() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_skinning_instance
      // LOW_CODEGEN::END::CUSTOM:GETTER_skinning_instance

      return TYPE_SOA(SkeletalRenderObject, skinning_instance,
                      SkinningInstance);
    }
    void SkeletalRenderObject::set_skinning_instance(
        SkinningInstance p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_skinning_instance
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_skinning_instance

      // Set new value
      TYPE_SOA(SkeletalRenderObject, skinning_instance,
               SkinningInstance) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_skinning_instance
      // LOW_CODEGEN::END::CUSTOM:SETTER_skinning_instance

      broadcast_observable(N(skinning_instance));
    }

    Low::Util::List<MeshInstanceNode> &
    SkeletalRenderObject::get_nodes() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_nodes
      // LOW_CODEGEN::END::CUSTOM:GETTER_nodes

      return TYPE_SOA(SkeletalRenderObject, nodes,
                      Low::Util::List<MeshInstanceNode>);
    }

    bool SkeletalRenderObject::is_dirty() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_dirty
      // LOW_CODEGEN::END::CUSTOM:GETTER_dirty

      return TYPE_SOA(SkeletalRenderObject, dirty, bool);
    }
    void SkeletalRenderObject::toggle_dirty()
    {
      set_dirty(!is_dirty());
    }

    void SkeletalRenderObject::set_dirty(bool p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_dirty
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_dirty

      // Set new value

      if (p_Value) {
        mark_dirty();
      } else {
        TYPE_SOA(SkeletalRenderObject, dirty, bool) = p_Value;
      }

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_dirty
      if (p_Value) {
        ms_Dirty.insert(get_id());
      }
      // LOW_CODEGEN::END::CUSTOM:SETTER_dirty

      broadcast_observable(N(dirty));
    }

    void SkeletalRenderObject::mark_dirty()
    {
      if (!is_dirty()) {
        TYPE_SOA(SkeletalRenderObject, dirty, bool) = true;
        // LOW_CODEGEN:BEGIN:CUSTOM:MARK_dirty
        ms_Dirty.insert(get_id());
        // LOW_CODEGEN::END::CUSTOM:MARK_dirty
      }
    }

    Low::Util::Name SkeletalRenderObject::get_name() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_name
      // LOW_CODEGEN::END::CUSTOM:GETTER_name

      return TYPE_SOA(SkeletalRenderObject, name, Low::Util::Name);
    }
    void SkeletalRenderObject::set_name(Low::Util::Name p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_name
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_name

      // Set new value
      TYPE_SOA(SkeletalRenderObject, name, Low::Util::Name) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_name
      // LOW_CODEGEN::END::CUSTOM:SETTER_name

      broadcast_observable(N(name));
    }

    SkeletalRenderObject
    SkeletalRenderObject::make(RenderScene p_RenderScene,
                               Low::Renderer::Mesh p_Mesh)
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_make
      _LOW_ASSERT(p_RenderScene.is_alive());

      SkeletalRenderObject l_Handle = make(N(SkeletalRenderObject));
      l_Handle.set_render_scene_handle(p_RenderScene.get_id());
      l_Handle.set_mesh(p_Mesh);

      LOW_ASSERT(p_Mesh.is_alive(),
                 "Cannot initialize skeletal render object without "
                 "valid mesh");

      return l_Handle;
      // LOW_CODEGEN::END::CUSTOM:FUNCTION_make
    }

    uint32_t SkeletalRenderObject::create_instance(u32 &p_PageIndex,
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
          if (!ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Occupied) {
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

    u32 SkeletalRenderObject::create_page()
    {
      const u32 l_Capacity = get_capacity();
      LOW_ASSERT(
          (l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
          "Could not increase capacity for SkeletalRenderObject.");

      Low::Util::Instances::Page *l_Page =
          new Low::Util::Instances::Page;
      Low::Util::Instances::initialize_page(
          l_Page, SkeletalRenderObject::Data::get_size(),
          ms_PageSize);
      ms_Pages.push_back(l_Page);

      ms_Capacity = l_Capacity + l_Page->size;
      return static_cast<u32>(ms_Pages.size() - 1);
    }

    bool SkeletalRenderObject::get_page_for_index(const u32 p_Index,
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

  } // namespace Renderer
} // namespace Low
