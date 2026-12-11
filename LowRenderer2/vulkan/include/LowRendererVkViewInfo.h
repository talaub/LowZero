#pragma once

#include "LowRenderer2Api.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE

#include "LowRendererVulkan.h"
#include "LowRendererPointLight.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Renderer {
    namespace Vulkan {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      struct LOW_RENDERER2_API ViewInfo : public Low::Util::Handle
      {
      public:
        struct Data
        {
        public:
          Util::Set<PointLight> dirty_point_lights;
          Util::Set<u32> freed_point_light_slots;
          ShadowPassViewData shadow_pass_data;
          DirectionalLightShadowInfo directional_light_shadow_info;
          AllocatedBuffer view_data_buffer;
          AllocatedBuffer directional_light_buffer;
          VkDescriptorSet view_data_descriptor_set;
          VkDescriptorSet lighting_descriptor_set;
          Low::Util::List<StagingBuffer> staging_buffers;
          bool initialized;
          VkDescriptorSet gbuffer_descriptor_set;
          AllocatedBuffer point_light_cluster_buffer;
          AllocatedBuffer point_light_buffer;
          Low::Math::UVector3 light_clusters;
          uint32_t light_cluster_count;
          AllocatedBuffer ui_drawcommand_buffer;
          AllocatedBuffer debug_geometry_buffer;
          AllocatedBuffer object_id_buffer;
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
        static Low::Util::List<ViewInfo> ms_LivingInstances;
#pragma warning(pop)

        const static Low::Util::TypeIdentifier IDENTIFIER;

        [[nodiscard]] static u16 type_id()
        {
          return ms_TypeId;
        }

        static ViewInfo make(Low::Util::Name p_Name);
        static Low::Util::Handle _make(Low::Util::Name p_Name);
        explicit ViewInfo(const ViewInfo &p_Copy)
            : Low::Util::Handle(p_Copy.m_Id)
        {
        }

        void destroy();

        static void initialize();
        static void cleanup();

        ViewInfo(u64 p_Id) : Low::Util::Handle(p_Id)
        {
        }
        ViewInfo() : Low::Util::Handle()
        {
        }
        ViewInfo(Low::Util::Handle p_Handle)
            : Low::Util::Handle(p_Handle.get_id())
        {
        }

        using Handle::operator=;

        ViewInfo &operator=(const ViewInfo &) = default;
        ViewInfo &operator=(ViewInfo &&) noexcept = default;

        static uint32_t living_count()
        {
          return static_cast<uint32_t>(ms_LivingInstances.size());
        }
        static ViewInfo *living_instances()
        {
          return ms_LivingInstances.data();
        }

        static ViewInfo create_handle_by_index(u32 p_Index);

        static ViewInfo find_by_index(uint32_t p_Index);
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

        ViewInfo duplicate(Low::Util::Name p_Name) const;
        static ViewInfo duplicate(ViewInfo p_Handle,
                                  Low::Util::Name p_Name);
        static Low::Util::Handle
        _duplicate(Low::Util::Handle p_Handle,
                   Low::Util::Name p_Name);

        static ViewInfo find_by_name(Low::Util::Name p_Name);
        static Low::Util::Handle
        _find_by_name(Low::Util::Name p_Name);

        static void serialize(Low::Util::Handle p_Handle,
                              Low::Util::Serial::Node &p_Node);
        static Low::Util::Handle
        deserialize(Low::Util::Serial::Node &p_Node,
                    Low::Util::Handle p_Creator);
        static bool is_alive(Low::Util::Handle p_Handle)
        {
          ViewInfo l_Handle = p_Handle.get_id();
          return l_Handle.is_alive();
        }

        static void destroy(Low::Util::Handle p_Handle)
        {
          _LOW_ASSERT(is_alive(p_Handle));
          ViewInfo l_ViewInfo = p_Handle.get_id();
          l_ViewInfo.destroy();
        }

        Util::Set<PointLight> &get_dirty_point_lights() const;

        Util::Set<u32> &get_freed_point_light_slots() const;

        ShadowPassViewData &get_shadow_pass_data() const;
        void set_shadow_pass_data(ShadowPassViewData &p_Value);

        DirectionalLightShadowInfo &
        get_directional_light_shadow_info() const;
        void set_directional_light_shadow_info(
            DirectionalLightShadowInfo &p_Value);

        AllocatedBuffer get_view_data_buffer() const;
        void set_view_data_buffer(AllocatedBuffer p_Value);

        AllocatedBuffer get_directional_light_buffer() const;
        void set_directional_light_buffer(AllocatedBuffer p_Value);

        VkDescriptorSet get_view_data_descriptor_set() const;
        void set_view_data_descriptor_set(VkDescriptorSet p_Value);

        VkDescriptorSet get_lighting_descriptor_set() const;
        void set_lighting_descriptor_set(VkDescriptorSet p_Value);

        Low::Util::List<StagingBuffer> &get_staging_buffers() const;
        void
        set_staging_buffers(Low::Util::List<StagingBuffer> &p_Value);

        bool is_initialized() const;
        void set_initialized(bool p_Value);
        void toggle_initialized();

        VkDescriptorSet get_gbuffer_descriptor_set() const;
        void set_gbuffer_descriptor_set(VkDescriptorSet p_Value);

        AllocatedBuffer get_point_light_cluster_buffer() const;
        void set_point_light_cluster_buffer(AllocatedBuffer p_Value);

        AllocatedBuffer get_point_light_buffer() const;
        void set_point_light_buffer(AllocatedBuffer p_Value);

        Low::Math::UVector3 get_light_clusters() const;
        void set_light_clusters(Low::Math::UVector3 p_Value);

        uint32_t get_light_cluster_count() const;
        void set_light_cluster_count(uint32_t p_Value);

        AllocatedBuffer get_ui_drawcommand_buffer() const;
        void set_ui_drawcommand_buffer(AllocatedBuffer p_Value);

        AllocatedBuffer get_debug_geometry_buffer() const;
        void set_debug_geometry_buffer(AllocatedBuffer p_Value);

        AllocatedBuffer get_object_id_buffer() const;
        void set_object_id_buffer(AllocatedBuffer p_Value);

        Low::Util::Name get_name() const;
        void set_name(Low::Util::Name p_Value);

        StagingBuffer &get_current_staging_buffer();
        size_t request_current_staging_buffer_space(
            const size_t p_RequestedSize, size_t *p_OutOffset);
        bool write_current_staging_buffer(void *p_Data,
                                          const size_t p_DataSize,
                                          const size_t p_Offset);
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

        // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
      };

      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    } // namespace Vulkan
  }   // namespace Renderer
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE

// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
