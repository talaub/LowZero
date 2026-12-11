#include "LowCoreScene.h"

#include <algorithm>

#include "LowUtil.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilProfiler.h"
#include "LowUtilConfig.h"
#include "LowUtilHashing.h"
#include "LowUtilSerialization.h"
#include "LowUtilObserverManager.h"

#include "LowCoreRegion.h"

// LOW_CODEGEN:BEGIN:CUSTOM:SOURCE_CODE
#include "LowUtilAssetManager.h"
#include "LowUtilJobManager.h"
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Core {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    u16 Scene::ms_TypeId = 0;
    const Low::Util::TypeIdentifier
        Scene::IDENTIFIER(LOW_NAME(1181529166), LOW_NAME(414761182));
    uint32_t Scene::ms_Capacity = 0u;
    uint32_t Scene::ms_PageSize = 0u;
    Low::Util::List<Scene> Scene::ms_LivingInstances;
    Low::Util::List<Low::Util::Instances::Page *> Scene::ms_Pages;

    Low::Util::Handle Scene::_make(Low::Util::Name p_Name)
    {
      return make(p_Name).get_id();
    }

    Scene Scene::make(Low::Util::Name p_Name)
    {
      return make(p_Name, 0ull);
    }

    Scene Scene::make(Low::Util::Name p_Name,
                      Low::Util::UniqueId p_UniqueId)
    {
      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      uint32_t l_Index = create_instance(l_PageIndex, l_SlotIndex);

      Scene l_Handle;
      l_Handle.m_Data.m_Index = l_Index;
      l_Handle.m_Data.m_Generation =
          ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
      l_Handle.m_Data.m_Type = Scene::ms_TypeId;

      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, Scene, regions,
                                 Low::Util::Set<Util::UniqueId>))
          Low::Util::Set<Util::UniqueId>();
      ACCESSOR_TYPE_SOA(l_Handle, Scene, loaded, bool) = false;
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, Scene, physics_world,
                                 Low::Core::Physics::World))
          Low::Core::Physics::World();
      new (ACCESSOR_TYPE_SOA_PTR(l_Handle, Scene, navigation_world,
                                 Low::Core::Navigation::World))
          Low::Core::Navigation::World();
      ACCESSOR_TYPE_SOA(l_Handle, Scene, name, Low::Util::Name) =
          Low::Util::Name(0u);

      l_Handle.set_name(p_Name);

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
      l_Handle.set_navigation_world(Navigation::World::make(p_Name));
      l_Handle.set_physics_world(PhysicsWorld::make(p_Name));
      // LOW_CODEGEN::END::CUSTOM:MAKE

      return l_Handle;
    }

    void Scene::destroy()
    {
      LOW_ASSERT(is_alive(), "Cannot destroy dead object");

      {
        // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY
        if (get_physics_world().is_alive()) {
          get_physics_world().destroy();
        }
        if (get_navigation_world().is_alive()) {
          get_navigation_world().destroy();
        }
        // LOW_CODEGEN::END::CUSTOM:DESTROY
      }

      broadcast_observable(OBSERVABLE_DESTROY);

      Low::Util::remove_unique_id(get_unique_id());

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

    void Scene::initialize()
    {
      const Low::Util::TypeIdentifier l_IdentifierNames(N(LowCore),
                                                        N(Scene));

      // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE

      // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

      ms_Capacity =
          Low::Util::Config::get_capacity(N(LowCore), N(Scene));

      ms_PageSize = Low::Math::Util::clamp(
          Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
      {
        u32 l_Capacity = 0u;
        while (l_Capacity < ms_Capacity) {
          Low::Util::Instances::Page *i_Page =
              new Low::Util::Instances::Page;
          Low::Util::Instances::initialize_page(
              i_Page, Scene::Data::get_size(), ms_PageSize);
          ms_Pages.push_back(i_Page);
          l_Capacity += ms_PageSize;
        }
        ms_Capacity = l_Capacity;
      }

      Low::Util::RTTI::TypeInfo l_TypeInfo;
      l_TypeInfo.name = N(Scene);
      l_TypeInfo.typeId = ms_TypeId;
      l_TypeInfo.get_capacity = &get_capacity;
      l_TypeInfo.is_alive = &Scene::is_alive;
      l_TypeInfo.destroy = &Scene::destroy;
      l_TypeInfo.serialize = &Scene::serialize;
      l_TypeInfo.deserialize = &Scene::deserialize;
      l_TypeInfo.find_by_index = &Scene::_find_by_index;
      l_TypeInfo.notify = &Scene::_notify;
      l_TypeInfo.post_load = nullptr;
      l_TypeInfo.find_by_name = &Scene::_find_by_name;
      l_TypeInfo.make_component = nullptr;
      l_TypeInfo.make_default = &Scene::_make;
      l_TypeInfo.duplicate_default = &Scene::_duplicate;
      l_TypeInfo.duplicate_component = nullptr;
      l_TypeInfo.get_living_instances =
          reinterpret_cast<Low::Util::RTTI::LivingInstancesGetter>(
              &Scene::living_instances);
      l_TypeInfo.get_living_count = &Scene::living_count;
      l_TypeInfo.component = false;
      l_TypeInfo.uiComponent = false;
      {
        // Property: regions
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(regions);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset = offsetof(Scene::Data, regions);
        l_PropertyInfo.size = sizeof(Scene::Data::regions);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::SET;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.get_regions();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, Scene, regions,
              Low::Util::Set<Util::UniqueId>);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((Low::Util::Set<Util::UniqueId> *)p_Data) =
              l_Handle.get_regions();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: regions
      }
      {
        // Property: loaded
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(loaded);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset = offsetof(Scene::Data, loaded);
        l_PropertyInfo.size = sizeof(Scene::Data::loaded);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.is_loaded();
          return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Scene, loaded,
                                            bool);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((bool *)p_Data) = l_Handle.is_loaded();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: loaded
      }
      {
        // Property: physics_world
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(physics_world);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(Scene::Data, physics_world);
        l_PropertyInfo.size = sizeof(Scene::Data::physics_world);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_PropertyInfo.handleType =
            Low::Core::Physics::World::IDENTIFIER;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.get_physics_world();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, Scene, physics_world,
              Low::Core::Physics::World);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((Low::Core::Physics::World *)p_Data) =
              l_Handle.get_physics_world();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: physics_world
      }
      {
        // Property: navigation_world
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(navigation_world);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset =
            offsetof(Scene::Data, navigation_world);
        l_PropertyInfo.size = sizeof(Scene::Data::navigation_world);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_PropertyInfo.handleType =
            Low::Core::Navigation::World::IDENTIFIER;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.get_navigation_world();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, Scene, navigation_world,
              Low::Core::Navigation::World);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((Low::Core::Navigation::World *)p_Data) =
              l_Handle.get_navigation_world();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: navigation_world
      }
      {
        // Property: unique_id
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(unique_id);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset = offsetof(Scene::Data, unique_id);
        l_PropertyInfo.size = sizeof(Scene::Data::unique_id);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::UINT64;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.get_unique_id();
          return (void *)&ACCESSOR_TYPE_SOA(
              p_Handle, Scene, unique_id, Low::Util::UniqueId);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {};
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((Low::Util::UniqueId *)p_Data) = l_Handle.get_unique_id();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: unique_id
      }
      {
        // Property: name
        Low::Util::RTTI::PropertyInfo l_PropertyInfo;
        l_PropertyInfo.name = N(name);
        l_PropertyInfo.editorProperty = false;
        l_PropertyInfo.dataOffset = offsetof(Scene::Data, name);
        l_PropertyInfo.size = sizeof(Scene::Data::name);
        l_PropertyInfo.containerType =
            Low::Util::RTTI::ContainerType::NONE;
        l_PropertyInfo.type = Low::Util::RTTI::PropertyType::NAME;
        l_PropertyInfo.handleType = 0;
        l_PropertyInfo.get_return =
            [](Low::Util::Handle p_Handle) -> void const * {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.get_name();
          return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Scene, name,
                                            Low::Util::Name);
        };
        l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                const void *p_Data) -> void {
          Scene l_Handle = p_Handle.get_id();
          l_Handle.set_name(*(Low::Util::Name *)p_Data);
        };
        l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                void *p_Data) {
          Scene l_Handle = p_Handle.get_id();
          *((Low::Util::Name *)p_Data) = l_Handle.get_name();
        };
        l_TypeInfo.properties[l_PropertyInfo.name] = l_PropertyInfo;
        // End property: name
      }
      {
        // Function: load
        Low::Util::RTTI::FunctionInfo l_FunctionInfo;
        l_FunctionInfo.name = N(load);
        l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
        l_FunctionInfo.handleType = 0;
        l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
        // End function: load
      }
      {
        // Function: unload
        Low::Util::RTTI::FunctionInfo l_FunctionInfo;
        l_FunctionInfo.name = N(unload);
        l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
        l_FunctionInfo.handleType = 0;
        l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
        // End function: unload
      }
      {
        // Function: _load
        Low::Util::RTTI::FunctionInfo l_FunctionInfo;
        l_FunctionInfo.name = N(_load);
        l_FunctionInfo.type = Low::Util::RTTI::PropertyType::VOID;
        l_FunctionInfo.handleType = 0;
        l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
        // End function: _load
      }
      {
        // Function: get_loaded_scene
        Low::Util::RTTI::FunctionInfo l_FunctionInfo;
        l_FunctionInfo.name = N(get_loaded_scene);
        l_FunctionInfo.type = Low::Util::RTTI::PropertyType::HANDLE;
        l_FunctionInfo.handleType = Scene::type_id();
        l_TypeInfo.functions[l_FunctionInfo.name] = l_FunctionInfo;
        // End function: get_loaded_scene
      }
      ms_TypeId = Low::Util::Handle::register_type_info(IDENTIFIER,
                                                        l_TypeInfo);

      // LOW_CODEGEN:BEGIN:CUSTOM:POSTINITIALIZE
      Util::AssetManager::AssetTypeBuilder l_Builder(N(Scene),
                                                     IDENTIFIER);
      l_Builder.auto_initialize(true)
          .initialize_on_startup(true)
          .add_asset_suffix(".scene.yaml");
      l_Builder.add_initialize_directory(
          Util::project_data_path("assets/scenes"), false);
      l_Builder.initializer(
          [](const Util::String &p_Path) -> Util::Handle {
            Util::Serial::Node l_Node =
                Util::Serial::load_yaml_file(p_Path.c_str());
            Scene l_Scene = deserialize(l_Node, Util::Handle::DEAD);
            return l_Scene.get_id();
          });
      Util::AssetManager::register_asset_type(l_Builder.build());
      // LOW_CODEGEN::END::CUSTOM:POSTINITIALIZE
    }

    void Scene::cleanup()
    {
      Low::Util::List<Scene> l_Instances = ms_LivingInstances;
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

    Low::Util::Handle Scene::_find_by_index(uint32_t p_Index)
    {
      return find_by_index(p_Index).get_id();
    }

    Scene Scene::find_by_index(uint32_t p_Index)
    {
      LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

      Scene l_Handle;
      l_Handle.m_Data.m_Index = p_Index;
      l_Handle.m_Data.m_Type = Scene::ms_TypeId;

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

    Scene Scene::create_handle_by_index(u32 p_Index)
    {
      if (p_Index < get_capacity()) {
        return find_by_index(p_Index);
      }

      Scene l_Handle;
      l_Handle.m_Data.m_Index = p_Index;
      l_Handle.m_Data.m_Generation = 0;
      l_Handle.m_Data.m_Type = Scene::ms_TypeId;

      return l_Handle;
    }

    bool Scene::is_alive() const
    {
      if (m_Data.m_Type != Scene::ms_TypeId) {
        return false;
      }
      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      if (!get_page_for_index(get_index(), l_PageIndex,
                              l_SlotIndex)) {
        return false;
      }
      Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
      return m_Data.m_Type == Scene::ms_TypeId &&
             l_Page->slots[l_SlotIndex].m_Occupied &&
             l_Page->slots[l_SlotIndex].m_Generation ==
                 m_Data.m_Generation;
    }

    uint32_t Scene::get_capacity()
    {
      return ms_Capacity;
    }

    Low::Util::Handle Scene::_find_by_name(Low::Util::Name p_Name)
    {
      return find_by_name(p_Name).get_id();
    }

    Scene Scene::find_by_name(Low::Util::Name p_Name)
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

    Scene Scene::duplicate(Low::Util::Name p_Name) const
    {
      _LOW_ASSERT(is_alive());

      Scene l_Handle = make(p_Name);
      l_Handle.set_loaded(is_loaded());
      if (get_physics_world().is_alive()) {
        l_Handle.set_physics_world(get_physics_world());
      }
      if (get_navigation_world().is_alive()) {
        l_Handle.set_navigation_world(get_navigation_world());
      }

      // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE

      // LOW_CODEGEN::END::CUSTOM:DUPLICATE

      return l_Handle;
    }

    Scene Scene::duplicate(Scene p_Handle, Low::Util::Name p_Name)
    {
      return p_Handle.duplicate(p_Name);
    }

    Low::Util::Handle Scene::_duplicate(Low::Util::Handle p_Handle,
                                        Low::Util::Name p_Name)
    {
      Scene l_Scene = p_Handle.get_id();
      return l_Scene.duplicate(p_Name);
    }

    void Scene::serialize(Low::Util::Serial::Node &p_Node) const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER

      p_Node["name"] = get_name();
      p_Node["unique_id"] = (Util::U64Id)get_unique_id();

      for (auto it = get_regions().begin(); it != get_regions().end();
           ++it) {
        p_Node["regions"].push_back(Util::U64Id(*it));
      }
      // LOW_CODEGEN::END::CUSTOM:SERIALIZER
    }

    void Scene::serialize(Low::Util::Handle p_Handle,
                          Low::Util::Serial::Node &p_Node)
    {
      Scene l_Scene = p_Handle.get_id();
      l_Scene.serialize(p_Node);
    }

    Low::Util::Handle
    Scene::deserialize(Low::Util::Serial::Node &p_Node,
                       Low::Util::Handle p_Creator)
    {

      // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER

      Scene l_Scene = Scene::make(p_Node["name"].as<Util::Name>());
      l_Scene.set_unique_id(p_Node["unique_id"].as<Util::U64Id>());

      for (auto [i_Key, i_Value] : p_Node["regions"]) {
        Region i_Region =
            Util::find_handle_by_unique_id(i_Value.as<Util::U64Id>())
                .get_id();

        if (i_Region.is_alive()) {
          i_Region.set_scene(l_Scene);
        }
      }

      return l_Scene;
      // LOW_CODEGEN::END::CUSTOM:DESERIALIZER
    }

    void
    Scene::broadcast_observable(Low::Util::Name p_Observable) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      Low::Util::notify(l_Key);
    }

    u64 Scene::observe(
        Low::Util::Name p_Observable,
        Low::Util::Function<void(Low::Util::Handle, Low::Util::Name)>
            p_Observer) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      return Low::Util::observe(l_Key, p_Observer);
    }

    u64 Scene::observe(Low::Util::Name p_Observable,
                       Low::Util::Handle p_Observer) const
    {
      Low::Util::ObserverKey l_Key;
      l_Key.handleId = get_id();
      l_Key.observableName = p_Observable.m_Index;

      return Low::Util::observe(l_Key, p_Observer);
    }

    void Scene::notify(Low::Util::Handle p_Observed,
                       Low::Util::Name p_Observable)
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY

      // LOW_CODEGEN::END::CUSTOM:NOTIFY
    }

    void Scene::_notify(Low::Util::Handle p_Observer,
                        Low::Util::Handle p_Observed,
                        Low::Util::Name p_Observable)
    {
      Scene l_Scene = p_Observer.get_id();
      l_Scene.notify(p_Observed, p_Observable);
    }

    Low::Util::Set<Util::UniqueId> &Scene::get_regions() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_regions

      // LOW_CODEGEN::END::CUSTOM:GETTER_regions

      return TYPE_SOA(Scene, regions, Low::Util::Set<Util::UniqueId>);
    }

    bool Scene::is_loaded() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_loaded

      // LOW_CODEGEN::END::CUSTOM:GETTER_loaded

      return TYPE_SOA(Scene, loaded, bool);
    }
    void Scene::toggle_loaded()
    {
      set_loaded(!is_loaded());
    }

    void Scene::set_loaded(bool p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_loaded

      // LOW_CODEGEN::END::CUSTOM:PRESETTER_loaded

      // Set new value
      TYPE_SOA(Scene, loaded, bool) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_loaded

      // LOW_CODEGEN::END::CUSTOM:SETTER_loaded

      broadcast_observable(N(loaded));
    }

    Low::Core::Physics::World Scene::get_physics_world() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_physics_world
      // LOW_CODEGEN::END::CUSTOM:GETTER_physics_world

      return TYPE_SOA(Scene, physics_world,
                      Low::Core::Physics::World);
    }
    void Scene::set_physics_world(Low::Core::Physics::World p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_physics_world
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_physics_world

      // Set new value
      TYPE_SOA(Scene, physics_world, Low::Core::Physics::World) =
          p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_physics_world
      // LOW_CODEGEN::END::CUSTOM:SETTER_physics_world

      broadcast_observable(N(physics_world));
    }

    Low::Core::Navigation::World Scene::get_navigation_world() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_navigation_world
      // LOW_CODEGEN::END::CUSTOM:GETTER_navigation_world

      return TYPE_SOA(Scene, navigation_world,
                      Low::Core::Navigation::World);
    }
    void
    Scene::set_navigation_world(Low::Core::Navigation::World p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_navigation_world
      // LOW_CODEGEN::END::CUSTOM:PRESETTER_navigation_world

      // Set new value
      TYPE_SOA(Scene, navigation_world,
               Low::Core::Navigation::World) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_navigation_world
      // LOW_CODEGEN::END::CUSTOM:SETTER_navigation_world

      broadcast_observable(N(navigation_world));
    }

    Low::Util::UniqueId Scene::get_unique_id() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_unique_id

      // LOW_CODEGEN::END::CUSTOM:GETTER_unique_id

      return TYPE_SOA(Scene, unique_id, Low::Util::UniqueId);
    }
    void Scene::set_unique_id(Low::Util::UniqueId p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_unique_id

      // LOW_CODEGEN::END::CUSTOM:PRESETTER_unique_id

      // Set new value
      TYPE_SOA(Scene, unique_id, Low::Util::UniqueId) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_unique_id

      // LOW_CODEGEN::END::CUSTOM:SETTER_unique_id

      broadcast_observable(N(unique_id));
    }

    Low::Util::Name Scene::get_name() const
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_name

      // LOW_CODEGEN::END::CUSTOM:GETTER_name

      return TYPE_SOA(Scene, name, Low::Util::Name);
    }
    void Scene::set_name(Low::Util::Name p_Value)
    {
      _LOW_ASSERT(is_alive());

      // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_name

      // LOW_CODEGEN::END::CUSTOM:PRESETTER_name

      // Set new value
      TYPE_SOA(Scene, name, Low::Util::Name) = p_Value;

      // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_name

      // LOW_CODEGEN::END::CUSTOM:SETTER_name

      broadcast_observable(N(name));
    }

    void Scene::load()
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_load

      for (auto it = ms_LivingInstances.begin();
           it != ms_LivingInstances.end(); ++it) {
        it->unload();
      }

      _load();
      // LOW_CODEGEN::END::CUSTOM:FUNCTION_load
    }

    void Scene::unload()
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_unload

      set_loaded(false);

      for (auto it = get_regions().begin(); it != get_regions().end();
           ++it) {
        Region i_Region =
            Util::find_handle_by_unique_id(*it).get_id();
        if (i_Region.is_loaded()) {
          i_Region.unload_entities();
        }
      }
      // LOW_CODEGEN::END::CUSTOM:FUNCTION_unload
    }

    void Scene::_load()
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION__load

      for (auto it = get_regions().begin(); it != get_regions().end();
           ++it) {
        Region i_Region =
            Util::find_handle_by_unique_id(*it).get_id();
        if (!i_Region.is_streaming_enabled()) {
          i_Region.load_entities();
        }
      }
      LOW_LOG_DEBUG << "Scene '" << get_name() << "' loaded"
                    << LOW_LOG_END;
      set_loaded(true);
      // LOW_CODEGEN::END::CUSTOM:FUNCTION__load
    }

    Scene Scene::get_loaded_scene()
    {
      // LOW_CODEGEN:BEGIN:CUSTOM:FUNCTION_get_loaded_scene

      for (auto it = ms_LivingInstances.begin();
           it != ms_LivingInstances.end(); ++it) {
        if (it->is_loaded()) {
          return *it;
        }
      }

      return 0;
      // LOW_CODEGEN::END::CUSTOM:FUNCTION_get_loaded_scene
    }

    uint32_t Scene::create_instance(u32 &p_PageIndex,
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

    u32 Scene::create_page()
    {
      const u32 l_Capacity = get_capacity();
      LOW_ASSERT((l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
                 "Could not increase capacity for Scene.");

      Low::Util::Instances::Page *l_Page =
          new Low::Util::Instances::Page;
      Low::Util::Instances::initialize_page(
          l_Page, Scene::Data::get_size(), ms_PageSize);
      ms_Pages.push_back(l_Page);

      ms_Capacity = l_Capacity + l_Page->size;
      return static_cast<u32>(ms_Pages.size() - 1);
    }

    bool Scene::get_page_for_index(const u32 p_Index,
                                   u32 &p_PageIndex, u32 &p_SlotIndex)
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

  } // namespace Core
} // namespace Low
