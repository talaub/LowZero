#pragma once

#include "LowCoreApi.h"

#include "LowUtilHandle.h"
#include "LowUtilName.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

#include "LowMath.h"

// LOW_CODEGEN:BEGIN:CUSTOM:HEADER_CODE
#include "LowRendererUiCanvas.h"
#include "LowRendererRenderView.h"
// LOW_CODEGEN::END::CUSTOM:HEADER_CODE

namespace Low {
  namespace Core {
    namespace UI {
      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
      struct Element;
      struct WidgetAsset;
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

      struct LOW_CORE_API Screen : public Low::Util::Handle
      {
      public:
        struct Data
        {
        public:
          Util::List<Core::UI::Element> elements;
          Low::Math::Vector2 pixel_position;
          Low::Math::Vector2 pixel_size;
          float zoom;
          Low::Renderer::UiCanvas canvas;
          Low::Renderer::RenderView render_view;
          Low::Util::UniqueId unique_id;
          bool dirty;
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
        static Low::Util::List<Screen> ms_LivingInstances;
#pragma warning(pop)

        const static Low::Util::TypeIdentifier IDENTIFIER;

        [[nodiscard]] static u16 type_id()
        {
          return ms_TypeId;
        }

      private:
        static Screen make(Low::Util::Name p_Name);
        static Low::Util::Handle _make(Low::Util::Name p_Name);
        static Screen make(Low::Util::Name p_Name,
                           Low::Util::UniqueId p_UniqueId);

      public:
        explicit Screen(const Screen &p_Copy)
            : Low::Util::Handle(p_Copy.m_Id)
        {
        }

        void destroy();

        static void initialize();
        static void cleanup();

        Screen(u64 p_Id) : Low::Util::Handle(p_Id)
        {
        }
        Screen() : Low::Util::Handle()
        {
        }
        Screen(Low::Util::Handle p_Handle)
            : Low::Util::Handle(p_Handle.get_id())
        {
        }

        using Handle::operator=;

        Screen &operator=(const Screen &) = default;
        Screen &operator=(Screen &&) noexcept = default;

        static uint32_t living_count()
        {
          return static_cast<uint32_t>(ms_LivingInstances.size());
        }
        static Screen *living_instances()
        {
          return ms_LivingInstances.data();
        }

        static Screen create_handle_by_index(u32 p_Index);

        static Screen find_by_index(uint32_t p_Index);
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

        Screen duplicate(Low::Util::Name p_Name) const;
        static Screen duplicate(Screen p_Handle,
                                Low::Util::Name p_Name);
        static Low::Util::Handle
        _duplicate(Low::Util::Handle p_Handle,
                   Low::Util::Name p_Name);

        static Screen find_by_name(Low::Util::Name p_Name);
        static Low::Util::Handle
        _find_by_name(Low::Util::Name p_Name);

        static void serialize(Low::Util::Handle p_Handle,
                              Low::Util::Serial::Node &p_Node);
        static Low::Util::Handle
        deserialize(Low::Util::Serial::Node &p_Node,
                    Low::Util::Handle p_Creator);
        static bool is_alive(Low::Util::Handle p_Handle)
        {
          Screen l_Handle = p_Handle.get_id();
          return l_Handle.is_alive();
        }

        static void destroy(Low::Util::Handle p_Handle)
        {
          _LOW_ASSERT(is_alive(p_Handle));
          Screen l_Screen = p_Handle.get_id();
          l_Screen.destroy();
        }

        Util::List<Core::UI::Element> &get_elements() const;

        Low::Math::Vector2 pixel_position() const;
        void pixel_position(Low::Math::Vector2 p_Value);
        void pixel_position(float p_X, float p_Y);
        void pixel_position_x(float p_Value);
        void pixel_position_y(float p_Value);

        Low::Math::Vector2 pixel_size() const;
        void pixel_size(Low::Math::Vector2 p_Value);
        void pixel_size(float p_X, float p_Y);
        void pixel_size_x(float p_Value);
        void pixel_size_y(float p_Value);

        float zoom() const;
        void zoom(float p_Value);

        Low::Renderer::UiCanvas get_canvas() const;
        void set_canvas(Low::Renderer::UiCanvas p_Value);

        Low::Renderer::RenderView &get_render_view() const;

        Low::Util::UniqueId get_unique_id() const;

        bool is_dirty() const;
        void set_dirty(bool p_Value);
        void toggle_dirty();
        void mark_dirty();

        Low::Util::Name get_name() const;
        void set_name(Low::Util::Name p_Value);

        static Low::Core::UI::Screen
        make(Low::Util::Name p_Name,
             Low::Renderer::RenderView p_RenderView);
        static Low::Core::UI::Screen make_from_widget_asset(
            Low::Util::Name p_Name,
            Low::Core::UI::WidgetAsset p_WidgetAsset,
            Low::Renderer::RenderView p_RenderView);
        void add_element(Low::Core::UI::Element p_Element);
        static bool get_page_for_index(const u32 p_Index,
                                       u32 &p_PageIndex,
                                       u32 &p_SlotIndex);

      private:
        static u32 ms_Capacity;
        static u32 ms_PageSize;
        static u32 create_instance(u32 &p_PageIndex,
                                   u32 &p_SlotIndex);
        static u32 create_page();
        void set_render_view(Low::Renderer::RenderView &p_Value);
        void set_unique_id(Low::Util::UniqueId p_Value);

        // LOW_CODEGEN:BEGIN:CUSTOM:STRUCT_END_CODE
        // LOW_CODEGEN::END::CUSTOM:STRUCT_END_CODE
      };

      // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_STRUCT_CODE
      // LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_STRUCT_CODE

    } // namespace UI
  }   // namespace Core
} // namespace Low

// LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_AFTER_HEADER_CODE
// LOW_CODEGEN::END::CUSTOM:NAMESPACE_AFTER_HEADER_CODE
