#pragma once

#include "LowCoreApi.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE
#include "LowCoreNavigationWorld.h"
#include "LowCorePhysicsWorld.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Core {
    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

    struct LOW_CORE_API Scene : public Low::Util::Handle
    {
    public:
      struct Data
      {
      public:
        Low::Util::Set<Util::UniqueId> regions;
        bool loaded;
        Low::Core::Physics::World physics_world;
        Low::Core::Navigation::World navigation_world;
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
      static Low::Util::List<Scene> ms_LivingInstances;
#pragma warning(pop)

      const static Low::Util::TypeIdentifier IDENTIFIER;

      [[nodiscard]] static u16 type_id()
      {
        return ms_TypeId;
      }

      static Scene make(Low::Util::Name p_Name);
      static Low::Util::Handle _make(Low::Util::Name p_Name);
      static Scene make(Low::Util::Name p_Name,
                        Low::Util::UniqueId p_UniqueId);
      explicit Scene(const Scene &p_Copy)
          : Low::Util::Handle(p_Copy.m_Id)
      {
      }

      void destroy();

      static void initialize();
      static void cleanup();

      Scene(u64 p_Id) : Low::Util::Handle(p_Id)
      {
      }
      Scene() : Low::Util::Handle()
      {
      }
      Scene(Low::Util::Handle p_Handle)
          : Low::Util::Handle(p_Handle.get_id())
      {
      }

      using Handle::operator=;

      Scene &operator=(const Scene &) = default;
      Scene &operator=(Scene &&) noexcept = default;

      static uint32_t living_count()
      {
        return static_cast<uint32_t>(ms_LivingInstances.size());
      }
      static Scene *living_instances()
      {
        return ms_LivingInstances.data();
      }

      static Scene create_handle_by_index(u32 p_Index);

      static Scene find_by_index(uint32_t p_Index);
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

      Scene duplicate(Low::Util::Name p_Name) const;
      static Scene duplicate(Scene p_Handle, Low::Util::Name p_Name);
      static Low::Util::Handle _duplicate(Low::Util::Handle p_Handle,
                                          Low::Util::Name p_Name);

      static Scene find_by_name(Low::Util::Name p_Name);
      static Low::Util::Handle _find_by_name(Low::Util::Name p_Name);

      static void serialize(Low::Util::Handle p_Handle,
                            Low::Util::Serial::Node &p_Node);
      static Low::Util::Handle
      deserialize(Low::Util::Serial::Node &p_Node,
                  Low::Util::Handle p_Creator);
      static bool is_alive(Low::Util::Handle p_Handle)
      {
        Scene l_Handle = p_Handle.get_id();
        return l_Handle.is_alive();
      }

      static void destroy(Low::Util::Handle p_Handle)
      {
        _LOW_ASSERT(is_alive(p_Handle));
        Scene l_Scene = p_Handle.get_id();
        l_Scene.destroy();
      }

      Low::Util::Set<Util::UniqueId> &get_regions() const;

      bool is_loaded() const;

      Low::Core::Physics::World get_physics_world() const;

      Low::Core::Navigation::World get_navigation_world() const;

      Low::Util::UniqueId get_unique_id() const;

      Low::Util::Name get_name() const;
      void set_name(Low::Util::Name p_Value);

      void load();
      void unload();
      static Scene get_loaded_scene();
      static bool get_page_for_index(const u32 p_Index,
                                     u32 &p_PageIndex,
                                     u32 &p_SlotIndex);

    private:
      static u32 ms_Capacity;
      static u32 ms_PageSize;
      static u32 create_instance(u32 &p_PageIndex, u32 &p_SlotIndex);
      static u32 create_page();
      void set_loaded(bool p_Value);
      void toggle_loaded();
      void set_physics_world(Low::Core::Physics::World p_Value);
      void set_navigation_world(Low::Core::Navigation::World p_Value);
      void set_unique_id(Low::Util::UniqueId p_Value);
      void _load();

      // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE

      // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
    };

    // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

  } // namespace Core
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
