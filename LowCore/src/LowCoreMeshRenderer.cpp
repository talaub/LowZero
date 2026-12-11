#include "LowCoreMeshRenderer.h"

#include <algorithm>

#include "LowUtil.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilProfiler.h"
#include "LowUtilConfig.h"
#include "LowUtilHashing.h"
#include "LowUtilSerialization.h"
#include "LowUtilObserverManager.h"

#include "LowCorePrefabInstance.h"
// LOW_CODEGEN:BEGIN:CUSTOM:SOURCE_CODE

#include "LowRendererResourceManager.h"
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Core {
    namespace Component {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      u16 MeshRenderer::ms_TypeId = 0;
      const Low::Util::TypeIdentifier
          MeshRenderer::IDENTIFIER(LOW_NAME(1181529166),
                                   LOW_NAME(1670531983));
      uint32_t MeshRenderer::ms_Capacity = 0u;
      uint32_t MeshRenderer::ms_PageSize = 0u;
      Low::Util::List<MeshRenderer> MeshRenderer::ms_LivingInstances;
      Low::Util::List<Low::Util::Instances::Page *>
          MeshRenderer::ms_Pages;

      Low::Util::Handle
      MeshRenderer::_make(Low::Util::Handle p_Entity)
      {
        Low::Core::Entity l_Entity = p_Entity.get_id();
        LOW_ASSERT(l_Entity.is_alive(),
                   "Cannot create component for dead entity");
        return make(l_Entity).get_id();
      }

      MeshRenderer MeshRenderer::make(Low::Core::Entity p_Entity)
      {
        return make(p_Entity, 0ull);
      }

      MeshRenderer MeshRenderer::make(Low::Core::Entity p_Entity,
                                      Low::Util::UniqueId p_UniqueId)
      {
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        uint32_t l_Index = create_instance(l_PageIndex, l_SlotIndex);

        MeshRenderer l_Handle;
        l_Handle.m_Data.m_Index = l_Index;
        l_Handle.m_Data.m_Generation =
            ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
        l_Handle.m_Data.m_Type = MeshRenderer::ms_TypeId;

        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, MeshRenderer, mesh,
                                   Low::Renderer::Mesh))
            Low::Renderer::Mesh();
        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, MeshRenderer, material,
                                   Low::Renderer::Material))
            Low::Renderer::Material();
        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, MeshRenderer,
                                   render_object,
                                   Low::Renderer::RenderObject))
            Low::Renderer::RenderObject();
        new (ACCESSOR_TYPE_SOA_PTR(l_Handle, MeshRenderer, entity,
                                   Low::Core::Entity))
            Low::Core::Entity();
        ACCESSOR_TYPE_SOA(l_Handle, MeshRenderer, dirty, bool) =
            false;

        l_Handle.set_entity(p_Entity);
        p_Entity.add_component(l_Handle);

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

        // LOW_CODEGEN::END::CUSTOM:MAKE

        return l_Handle;
      }

      void MeshRenderer::destroy()
      {
        LOW_ASSERT(is_alive(), "Cannot destroy dead object");

        {
          // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY

          if (get_render_object().is_alive()) {
            get_render_object().destroy();
          }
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

      void MeshRenderer::initialize()
      {
        const Low::Util::TypeIdentifier l_IdentifierNames(
            N(LowCore), N(MeshRenderer));

        // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE

        // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

        ms_Capacity = Low::Util::Config::get_capacity(
            N(LowCore), N(MeshRenderer));

        ms_PageSize = Low::Math::Util::clamp(
            Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
        {
          u32 l_Capacity = 0u;
          while (l_Capacity < ms_Capacity) {
            Low::Util::Instances::Page *i_Page =
                new Low::Util::Instances::Page;
            Low::Util::Instances::initialize_page(
                i_Page, MeshRenderer::Data::get_size(), ms_PageSize);
            ms_Pages.push_back(i_Page);
            l_Capacity += ms_PageSize;
          }
          ms_Capacity = l_Capacity;
        }

        Low::Util::RTTI::TypeInfo l_TypeInfo;
        l_TypeInfo.name = N(MeshRenderer);
        l_TypeInfo.typeId = ms_TypeId;
        l_TypeInfo.get_capacity = &get_capacity;
        l_TypeInfo.is_alive = &MeshRenderer::is_alive;
        l_TypeInfo.destroy = &MeshRenderer::destroy;
        l_TypeInfo.serialize = &MeshRenderer::serialize;
        l_TypeInfo.deserialize = &MeshRenderer::deserialize;
        l_TypeInfo.find_by_index = &MeshRenderer::_find_by_index;
        l_TypeInfo.notify = &MeshRenderer::_notify;
        l_TypeInfo.post_load = nullptr;
        l_TypeInfo.make_default = nullptr;
        l_TypeInfo.make_component = &MeshRenderer::_make;
        l_TypeInfo.duplicate_default = nullptr;
        l_TypeInfo.duplicate_component = &MeshRenderer::_duplicate;
        l_TypeInfo.get_living_instances =
            reinterpret_cast<Low::Util::RTTI::LivingInstancesGetter>(
                &MeshRenderer::living_instances);
        l_TypeInfo.get_living_count = &MeshRenderer::living_count;
        l_TypeInfo.component = true;
        l_TypeInfo.uiComponent = false;
        {
          // Property: mesh
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(mesh);
          l_PropertyInfo.editorProperty = true;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, mesh);
          l_PropertyInfo.size = sizeof(MeshRenderer::Data::mesh);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType = Low::Renderer::Mesh::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_mesh();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, MeshRenderer, mesh, Low::Renderer::Mesh);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_mesh(*(Low::Renderer::Mesh *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Renderer::Mesh *)p_Data) = l_Handle.get_mesh();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: mesh
        }
        {
          // Property: material
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(material);
          l_PropertyInfo.editorProperty = true;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, material);
          l_PropertyInfo.size = sizeof(MeshRenderer::Data::material);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType =
              Low::Renderer::Material::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_material();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, MeshRenderer, material,
                Low::Renderer::Material);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_material(*(Low::Renderer::Material *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Renderer::Material *)p_Data) =
                l_Handle.get_material();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: material
        }
        {
          // Property: render_object
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(render_object);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, render_object);
          l_PropertyInfo.size =
              sizeof(MeshRenderer::Data::render_object);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType =
              Low::Renderer::RenderObject::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_render_object();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, MeshRenderer, render_object,
                Low::Renderer::RenderObject);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_render_object(
                *(Low::Renderer::RenderObject *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Renderer::RenderObject *)p_Data) =
                l_Handle.get_render_object();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: render_object
        }
        {
          // Property: additional_fields
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(additional_fields);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, additional_fields);
          l_PropertyInfo.size =
              sizeof(MeshRenderer::Data::additional_fields);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type =
              Low::Util::RTTI::PropertyType::UNKNOWN;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_additional_fields();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, MeshRenderer,
                                              additional_fields,
                                              Low::Math::Vector4);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_additional_fields(
                *(Low::Math::Vector4 *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Math::Vector4 *)p_Data) =
                l_Handle.get_additional_fields();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: additional_fields
        }
        {
          // Property: entity
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(entity);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, entity);
          l_PropertyInfo.size = sizeof(MeshRenderer::Data::entity);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
          l_PropertyInfo.handleType = Low::Core::Entity::IDENTIFIER;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_entity();
            return (void *)&ACCESSOR_TYPE_SOA(
                p_Handle, MeshRenderer, entity, Low::Core::Entity);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_entity(*(Low::Core::Entity *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Core::Entity *)p_Data) = l_Handle.get_entity();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: entity
        }
        {
          // Property: unique_id
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(unique_id);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, unique_id);
          l_PropertyInfo.size = sizeof(MeshRenderer::Data::unique_id);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.get_unique_id();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, MeshRenderer,
                                              unique_id,
                                              Low::Util::UniqueId);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {};
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((Low::Util::UniqueId *)p_Data) =
                l_Handle.get_unique_id();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: unique_id
        }
        {
          // Property: dirty
          Low::Util::RTTI::PropertyInfo l_PropertyInfo;
          l_PropertyInfo.name = N(dirty);
          l_PropertyInfo.editorProperty = false;
          l_PropertyInfo.dataOffset =
              offsetof(MeshRenderer::Data, dirty);
          l_PropertyInfo.size = sizeof(MeshRenderer::Data::dirty);
          l_PropertyInfo.containerType =
              Low::Util::RTTI::ContainerType::NONE;
          l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
          l_PropertyInfo.handleType = 0;
          l_PropertyInfo.get_return =
              [](Low::Util::Handle p_Handle) -> void const * {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.is_dirty();
            return (void *)&ACCESSOR_TYPE_SOA(p_Handle, MeshRenderer,
                                              dirty, bool);
          };
          l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                  const void *p_Data) -> void {
            MeshRenderer l_Handle = p_Handle.get_id();
            l_Handle.set_dirty(*(bool *)p_Data);
          };
          l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                  void *p_Data) {
            MeshRenderer l_Handle = p_Handle.get_id();
            *((bool *)p_Data) = l_Handle.is_dirty();
          };
          l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
          // End property: dirty
        }
        ms_TypeId = Low::Util::Handle::register_type_info(IDENTIFIER,
                                                          l_TypeInfo);

        // LOW_CODEGEN:BEGIN:CUSTOM:POSTINITIALIZE

        // LOW_CODEGEN::END::CUSTOM:POSTINITIALIZE
      }

      void MeshRenderer::cleanup()
      {
        Low::Util::List<MeshRenderer> l_Instances =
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

      Low::Util::Handle MeshRenderer::_find_by_index(uint32_t p_Index)
      {
        return find_by_index(p_Index).get_id();
      }

      MeshRenderer MeshRenderer::find_by_index(uint32_t p_Index)
      {
        LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

        MeshRenderer l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Type = MeshRenderer::ms_TypeId;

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

      MeshRenderer MeshRenderer::create_handle_by_index(u32 p_Index)
      {
        if (p_Index < get_capacity()) {
          return find_by_index(p_Index);
        }

        MeshRenderer l_Handle;
        l_Handle.m_Data.m_Index = p_Index;
        l_Handle.m_Data.m_Generation = 0;
        l_Handle.m_Data.m_Type = MeshRenderer::ms_TypeId;

        return l_Handle;
      }

      bool MeshRenderer::is_alive() const
      {
        if (m_Data.m_Type != MeshRenderer::ms_TypeId) {
          return false;
        }
        u32 l_PageIndex = 0;
        u32 l_SlotIndex = 0;
        if (!get_page_for_index(get_index(), l_PageIndex,
                                l_SlotIndex)) {
          return false;
        }
        Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
        return m_Data.m_Type == MeshRenderer::ms_TypeId &&
               l_Page->slots[l_SlotIndex].m_Occupied &&
               l_Page->slots[l_SlotIndex].m_Generation ==
                   m_Data.m_Generation;
      }

      uint32_t MeshRenderer::get_capacity()
      {
        return ms_Capacity;
      }

      MeshRenderer
      MeshRenderer::duplicate(Low::Core::Entity p_Entity) const
      {
        _LOW_ASSERT(is_alive());

        MeshRenderer l_Handle = make(p_Entity);
        if (get_mesh().is_alive()) {
          l_Handle.set_mesh(get_mesh());
        }
        if (get_material().is_alive()) {
          l_Handle.set_material(get_material());
        }
        if (get_render_object().is_alive()) {
          l_Handle.set_render_object(get_render_object());
        }
        l_Handle.set_additional_fields(get_additional_fields());
        l_Handle.set_dirty(is_dirty());

        // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE

        // LOW_CODEGEN::END::CUSTOM:DUPLICATE

        return l_Handle;
      }

      MeshRenderer MeshRenderer::duplicate(MeshRenderer p_Handle,
                                           Low::Core::Entity p_Entity)
      {
        return p_Handle.duplicate(p_Entity);
      }

      Low::Util::Handle
      MeshRenderer::_duplicate(Low::Util::Handle p_Handle,
                               Low::Util::Handle p_Entity)
      {
        MeshRenderer l_MeshRenderer = p_Handle.get_id();
        Low::Core::Entity l_Entity = p_Entity.get_id();
        return l_MeshRenderer.duplicate(l_Entity);
      }

      void
      MeshRenderer::serialize(Low::Util::Serial::Node &p_Node) const
      {
        _LOW_ASSERT(is_alive());

        p_Node["additional_fields"] = get_additional_fields();
        p_Node["_unique_id"] = Low::Util::U64Id{get_unique_id()};

        // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER

        if (get_mesh().is_alive()) {
          p_Node["mesh"] = Util::U64Id{get_mesh().get_unique_id()};
        }
        if (get_material().is_alive()) {
          p_Node["material"] =
              Util::U64Id{get_material().get_unique_id()};
        }
        // LOW_CODEGEN::END::CUSTOM:SERIALIZER
      }

      void MeshRenderer::serialize(Low::Util::Handle p_Handle,
                                   Low::Util::Serial::Node &p_Node)
      {
        MeshRenderer l_MeshRenderer = p_Handle.get_id();
        l_MeshRenderer.serialize(p_Node);
      }

      Low::Util::Handle
      MeshRenderer::deserialize(Low::Util::Serial::Node &p_Node,
                                Low::Util::Handle p_Creator)
      {
        Low::Util::UniqueId l_HandleUniqueId = 0ull;
        if (p_Node["unique_id"]) {
          l_HandleUniqueId = p_Node["unique_id"].as<uint64_t>();
        } else if (p_Node["_unique_id"]) {
          l_HandleUniqueId = Low::Util::string_to_hash(
              p_Node["_unique_id"].as<Low::Util::String>());
        }

        MeshRenderer l_Handle =
            MeshRenderer::make(p_Creator.get_id(), l_HandleUniqueId);

        if (p_Node["additional_fields"]) {
          l_Handle.set_additional_fields(
              p_Node["additional_fields"].as<Low::Math::Vector4>());
        }
        if (p_Node["unique_id"]) {
          l_Handle.set_unique_id(
              p_Node["unique_id"].as<Low::Util::UniqueId>());
        }

        // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER

        l_Handle.set_mesh(0);
        if (p_Node["mesh"]) {
          l_Handle.set_mesh(
              Renderer::ResourceManager::find_asset<Renderer::Mesh>(
                  p_Node["mesh"].as<Util::U64Id>().val));
        }

        l_Handle.set_material(0);
        if (p_Node["material"]) {
          l_Handle.set_material(Renderer::ResourceManager::find_asset<
                                Renderer::Material>(
              p_Node["material"].as<Util::U64Id>().val));
        }
        // LOW_CODEGEN::END::CUSTOM:DESERIALIZER

        return l_Handle;
      }

      void MeshRenderer::broadcast_observable(
          Low::Util::Name p_Observable) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        Low::Util::notify(l_Key);
      }

      u64 MeshRenderer::observe(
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

      u64 MeshRenderer::observe(Low::Util::Name p_Observable,
                                Low::Util::Handle p_Observer) const
      {
        Low::Util::ObserverKey l_Key;
        l_Key.handleId = get_id();
        l_Key.observableName = p_Observable.m_Index;

        return Low::Util::observe(l_Key, p_Observer);
      }

      void MeshRenderer::notify(Low::Util::Handle p_Observed,
                                Low::Util::Name p_Observable)
      {
        // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY

        // LOW_CODEGEN::END::CUSTOM:NOTIFY
      }

      void MeshRenderer::_notify(Low::Util::Handle p_Observer,
                                 Low::Util::Handle p_Observed,
                                 Low::Util::Name p_Observable)
      {
        MeshRenderer l_MeshRenderer = p_Observer.get_id();
        l_MeshRenderer.notify(p_Observed, p_Observable);
      }

      Low::Renderer::Mesh MeshRenderer::get_mesh() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_mesh

        // LOW_CODEGEN::END::CUSTOM:GETTER_mesh

        return TYPE_SOA(MeshRenderer, mesh, Low::Renderer::Mesh);
      }
      void MeshRenderer::set_mesh(Low::Renderer::Mesh p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_mesh
        if (p_Value == get_mesh()) {
          return;
        }
        if (get_mesh().is_alive()) {
          get_mesh().dereference(get_id());
        }
        // LOW_CODEGEN::END::CUSTOM:PRESETTER_mesh

        if (get_mesh() != p_Value) {
          // Set dirty flags
          mark_dirty();

          // Set new value
          TYPE_SOA(MeshRenderer, mesh, Low::Renderer::Mesh) = p_Value;
          {
            Low::Core::Entity l_Entity = get_entity();
            if (l_Entity.has_component(
                    Low::Core::Component::PrefabInstance::
                        type_id())) {
              Low::Core::Component::PrefabInstance l_Instance =
                  l_Entity.get_component(
                      Low::Core::Component::PrefabInstance::
                          type_id());
              Low::Core::Prefab l_Prefab = l_Instance.get_prefab();
              if (l_Prefab.is_alive()) {
                l_Instance.override(
                    ms_TypeId, N(mesh),
                    !l_Prefab.compare_property(*this, N(mesh)));
              }
            }
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_mesh
          if (p_Value.is_alive()) {
            p_Value.reference(get_id());
          }
          // LOW_CODEGEN::END::CUSTOM:SETTER_mesh

          broadcast_observable(N(mesh));
        }
      }

      Low::Renderer::Material MeshRenderer::get_material() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_material

        // LOW_CODEGEN::END::CUSTOM:GETTER_material

        return TYPE_SOA(MeshRenderer, material,
                        Low::Renderer::Material);
      }
      void MeshRenderer::set_material(Low::Renderer::Material p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_material

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_material

        if (get_material() != p_Value) {
          // Set dirty flags
          mark_dirty();

          // Set new value
          TYPE_SOA(MeshRenderer, material, Low::Renderer::Material) =
              p_Value;
          {
            Low::Core::Entity l_Entity = get_entity();
            if (l_Entity.has_component(
                    Low::Core::Component::PrefabInstance::
                        type_id())) {
              Low::Core::Component::PrefabInstance l_Instance =
                  l_Entity.get_component(
                      Low::Core::Component::PrefabInstance::
                          type_id());
              Low::Core::Prefab l_Prefab = l_Instance.get_prefab();
              if (l_Prefab.is_alive()) {
                l_Instance.override(
                    ms_TypeId, N(material),
                    !l_Prefab.compare_property(*this, N(material)));
              }
            }
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_material

          // LOW_CODEGEN::END::CUSTOM:SETTER_material

          broadcast_observable(N(material));
        }
      }

      Low::Renderer::RenderObject
      MeshRenderer::get_render_object() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_render_object

        // LOW_CODEGEN::END::CUSTOM:GETTER_render_object

        return TYPE_SOA(MeshRenderer, render_object,
                        Low::Renderer::RenderObject);
      }
      void MeshRenderer::set_render_object(
          Low::Renderer::RenderObject p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_render_object

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_render_object

        // Set new value
        TYPE_SOA(MeshRenderer, render_object,
                 Low::Renderer::RenderObject) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_render_object

        // LOW_CODEGEN::END::CUSTOM:SETTER_render_object

        broadcast_observable(N(render_object));
      }

      Low::Math::Vector4 MeshRenderer::get_additional_fields() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_additional_fields
        // LOW_CODEGEN::END::CUSTOM:GETTER_additional_fields

        return TYPE_SOA(MeshRenderer, additional_fields,
                        Low::Math::Vector4);
      }
      void
      MeshRenderer::set_additional_fields(Low::Math::Vector4 p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_additional_fields
        // LOW_CODEGEN::END::CUSTOM:PRESETTER_additional_fields

        // Set new value
        TYPE_SOA(MeshRenderer, additional_fields,
                 Low::Math::Vector4) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_additional_fields
        // LOW_CODEGEN::END::CUSTOM:SETTER_additional_fields

        broadcast_observable(N(additional_fields));
      }

      Low::Core::Entity MeshRenderer::get_entity() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_entity

        // LOW_CODEGEN::END::CUSTOM:GETTER_entity

        return TYPE_SOA(MeshRenderer, entity, Low::Core::Entity);
      }
      void MeshRenderer::set_entity(Low::Core::Entity p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_entity

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_entity

        // Set new value
        TYPE_SOA(MeshRenderer, entity, Low::Core::Entity) = p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_entity

        // LOW_CODEGEN::END::CUSTOM:SETTER_entity

        broadcast_observable(N(entity));
      }

      Low::Util::UniqueId MeshRenderer::get_unique_id() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_unique_id

        // LOW_CODEGEN::END::CUSTOM:GETTER_unique_id

        return TYPE_SOA(MeshRenderer, unique_id, Low::Util::UniqueId);
      }
      void MeshRenderer::set_unique_id(Low::Util::UniqueId p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_unique_id

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_unique_id

        // Set new value
        TYPE_SOA(MeshRenderer, unique_id, Low::Util::UniqueId) =
            p_Value;

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_unique_id

        // LOW_CODEGEN::END::CUSTOM:SETTER_unique_id

        broadcast_observable(N(unique_id));
      }

      bool MeshRenderer::is_dirty() const
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_dirty

        // LOW_CODEGEN::END::CUSTOM:GETTER_dirty

        return TYPE_SOA(MeshRenderer, dirty, bool);
      }
      void MeshRenderer::toggle_dirty()
      {
        set_dirty(!is_dirty());
      }

      void MeshRenderer::set_dirty(bool p_Value)
      {
        _LOW_ASSERT(is_alive());

        // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_dirty

        // LOW_CODEGEN::END::CUSTOM:PRESETTER_dirty

        // Set new value

        if (p_Value) {
          mark_dirty();
        } else {
          TYPE_SOA(MeshRenderer, dirty, bool) = p_Value;
        }

        // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_dirty

        // LOW_CODEGEN::END::CUSTOM:SETTER_dirty

        broadcast_observable(N(dirty));
      }

      void MeshRenderer::mark_dirty()
      {
        if (!is_dirty()) {
          TYPE_SOA(MeshRenderer, dirty, bool) = true;
          // LOW_CODEGEN:BEGIN:CUSTOM:MARK_dirty

          // LOW_CODEGEN::END::CUSTOM:MARK_dirty
        }
      }

      uint32_t MeshRenderer::create_instance(u32 &p_PageIndex,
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

      u32 MeshRenderer::create_page()
      {
        const u32 l_Capacity = get_capacity();
        LOW_ASSERT((l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
                   "Could not increase capacity for MeshRenderer.");

        Low::Util::Instances::Page *l_Page =
            new Low::Util::Instances::Page;
        Low::Util::Instances::initialize_page(
            l_Page, MeshRenderer::Data::get_size(), ms_PageSize);
        ms_Pages.push_back(l_Page);

        ms_Capacity = l_Capacity + l_Page->size;
        return static_cast<u32>(ms_Pages.size() - 1);
      }

      bool MeshRenderer::get_page_for_index(const u32 p_Index,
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

    } // namespace Component
  }   // namespace Core
} // namespace Low
