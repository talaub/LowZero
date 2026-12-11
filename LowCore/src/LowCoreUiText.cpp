#include "LowCoreUiText.h"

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
#include "LowCoreUiDisplay.h"
// LOW_CODEGEN::END::CUSTOM:SOURCE_CODE

namespace Low {
  namespace Core {
    namespace UI {
      namespace Component {
        // LOW_CODEGEN:BEGIN:CUSTOM:NAMESPACE_CODE
        Util::Set<Text> Text::ms_Dirty;
        // LOW_CODEGEN::END::CUSTOM:NAMESPACE_CODE

        u16 Text::ms_TypeId = 0;
        const Low::Util::TypeIdentifier
            Text::IDENTIFIER(LOW_NAME(1181529166),
                             LOW_NAME(2612594937));
        uint32_t Text::ms_Capacity = 0u;
        uint32_t Text::ms_PageSize = 0u;
        Low::Util::List<Text> Text::ms_LivingInstances;
        Low::Util::List<Low::Util::Instances::Page *> Text::ms_Pages;

        Low::Util::Handle Text::_make(Low::Util::Handle p_Element)
        {
          Low::Core::UI::Element l_Element = p_Element.get_id();
          LOW_ASSERT(l_Element.is_alive(),
                     "Cannot create component for dead element");
          return make(l_Element).get_id();
        }

        Text Text::make(Low::Core::UI::Element p_Element)
        {
          return make(p_Element, 0ull);
        }

        Text Text::make(Low::Core::UI::Element p_Element,
                        Low::Util::UniqueId p_UniqueId)
        {
          u32 l_PageIndex = 0;
          u32 l_SlotIndex = 0;
          uint32_t l_Index =
              create_instance(l_PageIndex, l_SlotIndex);

          Text l_Handle;
          l_Handle.m_Data.m_Index = l_Index;
          l_Handle.m_Data.m_Generation =
              ms_Pages[l_PageIndex]->slots[l_SlotIndex].m_Generation;
          l_Handle.m_Data.m_Type = Text::ms_TypeId;

          new (ACCESSOR_TYPE_SOA_PTR(
              l_Handle, Text, draw_commands,
              Low::Util::List<Low::Renderer::UiDrawCommand>))
              Low::Util::List<Low::Renderer::UiDrawCommand>();
          new (ACCESSOR_TYPE_SOA_PTR(l_Handle, Text, font,
                                     Low::Renderer::Font))
              Low::Renderer::Font();
          ACCESSOR_TYPE_SOA(l_Handle, Text, size, float) = 0.0f;
          new (ACCESSOR_TYPE_SOA_PTR(
              l_Handle, Text, content_fit_approach,
              TextContentFitOptions)) TextContentFitOptions();
          new (ACCESSOR_TYPE_SOA_PTR(
              l_Handle, Text, formatted_text_lines,
              Low::Util::List<Low::Util::String>))
              Low::Util::List<Low::Util::String>();
          new (ACCESSOR_TYPE_SOA_PTR(l_Handle, Text, element,
                                     Low::Core::UI::Element))
              Low::Core::UI::Element();
          ACCESSOR_TYPE_SOA(l_Handle, Text, full_dirty, bool) = false;
          ACCESSOR_TYPE_SOA(l_Handle, Text, align_dirty, bool) =
              false;
          ACCESSOR_TYPE_SOA(l_Handle, Text, format_dirty, bool) =
              false;

          l_Handle.set_element(p_Element);
          p_Element.add_component(l_Handle);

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

          p_Element.observe(N(canvas), l_Handle);
          if (p_Element.get_display().is_alive()) {
            p_Element.get_display().observe(
                N(absolute_pixel_position), l_Handle);
            p_Element.get_display().observe(N(absolute_rotation),
                                            l_Handle);
            p_Element.get_display().observe(N(absolute_pixel_scale),
                                            l_Handle);
            p_Element.get_display().observe(N(absolute_zoom),
                                            l_Handle);
          } else {
            LOW_LOG_WARN << "Added text UI component to an element "
                            "without display."
                         << LOW_LOG_END;
          }

          l_Handle.mark_full_dirty();

          ms_Dirty.insert(l_Handle);
          // LOW_CODEGEN::END::CUSTOM:MAKE

          return l_Handle;
        }

        void Text::destroy()
        {
          LOW_ASSERT(is_alive(), "Cannot destroy dead object");

          {
            // LOW_CODEGEN:BEGIN:CUSTOM:DESTROY

            for (Renderer::UiDrawCommand i_DrawCommand :
                 get_draw_commands()) {
              if (i_DrawCommand.is_alive()) {
                i_DrawCommand.destroy();
              }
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

        void Text::initialize()
        {
          const Low::Util::TypeIdentifier l_IdentifierNames(
              N(LowCore), N(Text));

          // LOW_CODEGEN:BEGIN:CUSTOM:PREINITIALIZE

          // LOW_CODEGEN::END::CUSTOM:PREINITIALIZE

          ms_Capacity =
              Low::Util::Config::get_capacity(N(LowCore), N(Text));

          ms_PageSize = Low::Math::Util::clamp(
              Low::Math::Util::next_power_of_two(ms_Capacity), 8, 32);
          {
            u32 l_Capacity = 0u;
            while (l_Capacity < ms_Capacity) {
              Low::Util::Instances::Page *i_Page =
                  new Low::Util::Instances::Page;
              Low::Util::Instances::initialize_page(
                  i_Page, Text::Data::get_size(), ms_PageSize);
              ms_Pages.push_back(i_Page);
              l_Capacity += ms_PageSize;
            }
            ms_Capacity = l_Capacity;
          }

          Low::Util::RTTI::TypeInfo l_TypeInfo;
          l_TypeInfo.name = N(Text);
          l_TypeInfo.typeId = ms_TypeId;
          l_TypeInfo.get_capacity = &get_capacity;
          l_TypeInfo.is_alive = &Text::is_alive;
          l_TypeInfo.destroy = &Text::destroy;
          l_TypeInfo.serialize = &Text::serialize;
          l_TypeInfo.deserialize = &Text::deserialize;
          l_TypeInfo.find_by_index = &Text::_find_by_index;
          l_TypeInfo.notify = &Text::_notify;
          l_TypeInfo.post_load = nullptr;
          l_TypeInfo.make_default = nullptr;
          l_TypeInfo.make_component = &Text::_make;
          l_TypeInfo.duplicate_default = nullptr;
          l_TypeInfo.duplicate_component = &Text::_duplicate;
          l_TypeInfo.get_living_instances = reinterpret_cast<
              Low::Util::RTTI::LivingInstancesGetter>(
              &Text::living_instances);
          l_TypeInfo.get_living_count = &Text::living_count;
          l_TypeInfo.component = false;
          l_TypeInfo.uiComponent = true;
          {
            // Property: draw_commands
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(draw_commands);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, draw_commands);
            l_PropertyInfo.size = sizeof(Text::Data::draw_commands);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::LIST;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::UNKNOWN;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_draw_commands();
              return (void *)&ACCESSOR_TYPE_SOA(
                  p_Handle, Text, draw_commands,
                  Low::Util::List<Low::Renderer::UiDrawCommand>);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_draw_commands(
                  *(Low::Util::List<Low::Renderer::UiDrawCommand> *)
                      p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((void **)p_Data) = &l_Handle.get_draw_commands();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: draw_commands
          }
          {
            // Property: text
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(text);
            l_PropertyInfo.editorProperty = true;
            l_PropertyInfo.dataOffset = offsetof(Text::Data, text);
            l_PropertyInfo.size = sizeof(Text::Data::text);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::STRING;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_text();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text, text,
                                                Low::Util::String);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_text(*(Low::Util::String *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              Low::Util::String &l_Data =
                  *(Low::Util::String *)p_Data;
              l_Data = l_Handle.get_text();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: text
          }
          {
            // Property: font
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(font);
            l_PropertyInfo.editorProperty = true;
            l_PropertyInfo.dataOffset = offsetof(Text::Data, font);
            l_PropertyInfo.size = sizeof(Text::Data::font);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_PropertyInfo.handleType =
                Low::Renderer::Font::IDENTIFIER;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_font();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text, font,
                                                Low::Renderer::Font);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_font(*(Low::Renderer::Font *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((Low::Renderer::Font *)p_Data) = l_Handle.get_font();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: font
          }
          {
            // Property: color
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(color);
            l_PropertyInfo.editorProperty = true;
            l_PropertyInfo.dataOffset = offsetof(Text::Data, color);
            l_PropertyInfo.size = sizeof(Text::Data::color);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::COLOR;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_color();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text, color,
                                                Low::Math::Color);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_color(*(Low::Math::Color *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((Low::Math::Color *)p_Data) = l_Handle.get_color();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: color
          }
          {
            // Property: size
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(size);
            l_PropertyInfo.editorProperty = true;
            l_PropertyInfo.dataOffset = offsetof(Text::Data, size);
            l_PropertyInfo.size = sizeof(Text::Data::size);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::FLOAT;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_size();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text, size,
                                                float);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_size(*(float *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((float *)p_Data) = l_Handle.get_size();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: size
          }
          {
            // Property: content_fit_approach
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(content_fit_approach);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, content_fit_approach);
            l_PropertyInfo.size =
                sizeof(Text::Data::content_fit_approach);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type = Low::Util::RTTI::PropertyType::ENUM;
            l_PropertyInfo.handleType =
                TextContentFitOptionsEnum::IDENTIFIER;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_content_fit_approach();
              return (void *)&ACCESSOR_TYPE_SOA(
                  p_Handle, Text, content_fit_approach,
                  TextContentFitOptions);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_content_fit_approach(
                  *(TextContentFitOptions *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((TextContentFitOptions *)p_Data) =
                  l_Handle.get_content_fit_approach();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: content_fit_approach
          }
          {
            // Property: formatted_text_lines
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(formatted_text_lines);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, formatted_text_lines);
            l_PropertyInfo.size =
                sizeof(Text::Data::formatted_text_lines);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::LIST;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::STRING;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_formatted_text_lines();
              return (void *)&ACCESSOR_TYPE_SOA(
                  p_Handle, Text, formatted_text_lines,
                  Low::Util::List<Low::Util::String>);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {};
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((void **)p_Data) =
                  &l_Handle.get_formatted_text_lines();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: formatted_text_lines
          }
          {
            // Property: element
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(element);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset = offsetof(Text::Data, element);
            l_PropertyInfo.size = sizeof(Text::Data::element);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::HANDLE;
            l_PropertyInfo.handleType =
                Low::Core::UI::Element::IDENTIFIER;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_element();
              return (void *)&ACCESSOR_TYPE_SOA(
                  p_Handle, Text, element, Low::Core::UI::Element);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_element(*(Low::Core::UI::Element *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((Low::Core::UI::Element *)p_Data) =
                  l_Handle.get_element();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: element
          }
          {
            // Property: unique_id
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(unique_id);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, unique_id);
            l_PropertyInfo.size = sizeof(Text::Data::unique_id);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type =
                Low::Util::RTTI::PropertyType::UINT64;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.get_unique_id();
              return (void *)&ACCESSOR_TYPE_SOA(
                  p_Handle, Text, unique_id, Low::Util::UniqueId);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {};
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((Low::Util::UniqueId *)p_Data) =
                  l_Handle.get_unique_id();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: unique_id
          }
          {
            // Property: full_dirty
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(full_dirty);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, full_dirty);
            l_PropertyInfo.size = sizeof(Text::Data::full_dirty);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.is_full_dirty();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text,
                                                full_dirty, bool);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_full_dirty(*(bool *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((bool *)p_Data) = l_Handle.is_full_dirty();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: full_dirty
          }
          {
            // Property: align_dirty
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(align_dirty);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, align_dirty);
            l_PropertyInfo.size = sizeof(Text::Data::align_dirty);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.is_align_dirty();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text,
                                                align_dirty, bool);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_align_dirty(*(bool *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((bool *)p_Data) = l_Handle.is_align_dirty();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: align_dirty
          }
          {
            // Property: format_dirty
            Low::Util::RTTI::PropertyInfo l_PropertyInfo;
            l_PropertyInfo.name = N(format_dirty);
            l_PropertyInfo.editorProperty = false;
            l_PropertyInfo.dataOffset =
                offsetof(Text::Data, format_dirty);
            l_PropertyInfo.size = sizeof(Text::Data::format_dirty);
            l_PropertyInfo.containerType =
                Low::Util::RTTI::ContainerType::NONE;
            l_PropertyInfo.type = Low::Util::RTTI::PropertyType::BOOL;
            l_PropertyInfo.handleType = 0;
            l_PropertyInfo.get_return =
                [](Low::Util::Handle p_Handle) -> void const * {
              Text l_Handle = p_Handle.get_id();
              l_Handle.is_format_dirty();
              return (void *)&ACCESSOR_TYPE_SOA(p_Handle, Text,
                                                format_dirty, bool);
            };
            l_PropertyInfo.set = [](Low::Util::Handle p_Handle,
                                    const void *p_Data) -> void {
              Text l_Handle = p_Handle.get_id();
              l_Handle.set_format_dirty(*(bool *)p_Data);
            };
            l_PropertyInfo.get = [](Low::Util::Handle p_Handle,
                                    void *p_Data) {
              Text l_Handle = p_Handle.get_id();
              *((bool *)p_Data) = l_Handle.is_format_dirty();
            };
            l_TypeInfo.properties[l_PropertyInfo.name] =
                l_PropertyInfo;
            // End property: format_dirty
          }
          ms_TypeId = Low::Util::Handle::register_type_info(
              IDENTIFIER, l_TypeInfo);

          // LOW_CODEGEN:BEGIN:CUSTOM:POSTINITIALIZE

          // LOW_CODEGEN::END::CUSTOM:POSTINITIALIZE
        }

        void Text::cleanup()
        {
          Low::Util::List<Text> l_Instances = ms_LivingInstances;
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

        Low::Util::Handle Text::_find_by_index(uint32_t p_Index)
        {
          return find_by_index(p_Index).get_id();
        }

        Text Text::find_by_index(uint32_t p_Index)
        {
          LOW_ASSERT(p_Index < get_capacity(), "Index out of bounds");

          Text l_Handle;
          l_Handle.m_Data.m_Index = p_Index;
          l_Handle.m_Data.m_Type = Text::ms_TypeId;

          u32 l_PageIndex = 0;
          u32 l_SlotIndex = 0;
          if (!get_page_for_index(p_Index, l_PageIndex,
                                  l_SlotIndex)) {
            l_Handle.m_Data.m_Generation = 0;
          }
          Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
          l_Handle.m_Data.m_Generation =
              l_Page->slots[l_SlotIndex].m_Generation;

          return l_Handle;
        }

        Text Text::create_handle_by_index(u32 p_Index)
        {
          if (p_Index < get_capacity()) {
            return find_by_index(p_Index);
          }

          Text l_Handle;
          l_Handle.m_Data.m_Index = p_Index;
          l_Handle.m_Data.m_Generation = 0;
          l_Handle.m_Data.m_Type = Text::ms_TypeId;

          return l_Handle;
        }

        bool Text::is_alive() const
        {
          if (m_Data.m_Type != Text::ms_TypeId) {
            return false;
          }
          u32 l_PageIndex = 0;
          u32 l_SlotIndex = 0;
          if (!get_page_for_index(get_index(), l_PageIndex,
                                  l_SlotIndex)) {
            return false;
          }
          Low::Util::Instances::Page *l_Page = ms_Pages[l_PageIndex];
          return m_Data.m_Type == Text::ms_TypeId &&
                 l_Page->slots[l_SlotIndex].m_Occupied &&
                 l_Page->slots[l_SlotIndex].m_Generation ==
                     m_Data.m_Generation;
        }

        uint32_t Text::get_capacity()
        {
          return ms_Capacity;
        }

        Text Text::duplicate(Low::Core::UI::Element p_Element) const
        {
          _LOW_ASSERT(is_alive());

          Text l_Handle = make(p_Element);
          l_Handle.set_draw_commands(get_draw_commands());
          l_Handle.set_text(get_text());
          if (get_font().is_alive()) {
            l_Handle.set_font(get_font());
          }
          l_Handle.set_color(get_color());
          l_Handle.set_size(get_size());
          l_Handle.set_content_fit_approach(
              get_content_fit_approach());
          l_Handle.set_full_dirty(is_full_dirty());
          l_Handle.set_align_dirty(is_align_dirty());
          l_Handle.set_format_dirty(is_format_dirty());

          // LOW_CODEGEN:BEGIN:CUSTOM:DUPLICATE

          // LOW_CODEGEN::END::CUSTOM:DUPLICATE

          return l_Handle;
        }

        Text Text::duplicate(Text p_Handle,
                             Low::Core::UI::Element p_Element)
        {
          return p_Handle.duplicate(p_Element);
        }

        Low::Util::Handle
        Text::_duplicate(Low::Util::Handle p_Handle,
                         Low::Util::Handle p_Element)
        {
          Text l_Text = p_Handle.get_id();
          Low::Core::UI::Element l_Element = p_Element.get_id();
          return l_Text.duplicate(l_Element);
        }

        void Text::serialize(Low::Util::Serial::Node &p_Node) const
        {
          _LOW_ASSERT(is_alive());

          p_Node["text"] = get_text().c_str();
          if (get_font().is_alive()) {
            get_font().serialize(p_Node["font"]);
          }
          p_Node["color"] = get_color();
          p_Node["size"] = get_size();
          Low::Util::Serial::serialize_enum(
              p_Node["content_fit_approach"],
              TextContentFitOptionsEnum::get_enum_id(),
              static_cast<uint8_t>(get_content_fit_approach()));
          p_Node["_unique_id"] = Low::Util::U64Id{get_unique_id()};

          // LOW_CODEGEN:BEGIN:CUSTOM:SERIALIZER

          // LOW_CODEGEN::END::CUSTOM:SERIALIZER
        }

        void Text::serialize(Low::Util::Handle p_Handle,
                             Low::Util::Serial::Node &p_Node)
        {
          Text l_Text = p_Handle.get_id();
          l_Text.serialize(p_Node);
        }

        Low::Util::Handle
        Text::deserialize(Low::Util::Serial::Node &p_Node,
                          Low::Util::Handle p_Creator)
        {
          Low::Util::UniqueId l_HandleUniqueId = 0ull;
          if (p_Node["unique_id"]) {
            l_HandleUniqueId = p_Node["unique_id"].as<uint64_t>();
          } else if (p_Node["_unique_id"]) {
            l_HandleUniqueId = Low::Util::string_to_hash(
                p_Node["_unique_id"].as<Low::Util::String>());
          }

          Text l_Handle =
              Text::make(p_Creator.get_id(), l_HandleUniqueId);

          if (p_Node["text"]) {
            l_Handle.set_text(p_Node["text"].as<Low::Util::String>());
          }
          if (p_Node["font"]) {
            l_Handle.set_font(Low::Renderer::Font::deserialize(
                                  p_Node["font"], l_Handle.get_id())
                                  .get_id());
          }
          if (p_Node["color"]) {
            l_Handle.set_color(
                p_Node["color"].as<Low::Math::Color>());
          }
          if (p_Node["size"]) {
            l_Handle.set_size(p_Node["size"].as<float>());
          }
          if (p_Node["content_fit_approach"]) {
            l_Handle.set_content_fit_approach(
                static_cast<TextContentFitOptions>(
                    Low::Util::Serial::deserialize_enum(
                        p_Node["content_fit_approach"])));
          }
          if (p_Node["unique_id"]) {
            l_Handle.set_unique_id(
                p_Node["unique_id"].as<Low::Util::UniqueId>());
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:DESERIALIZER

          // LOW_CODEGEN::END::CUSTOM:DESERIALIZER

          return l_Handle;
        }

        void
        Text::broadcast_observable(Low::Util::Name p_Observable) const
        {
          Low::Util::ObserverKey l_Key;
          l_Key.handleId = get_id();
          l_Key.observableName = p_Observable.m_Index;

          Low::Util::notify(l_Key);
        }

        u64 Text::observe(Low::Util::Name p_Observable,
                          Low::Util::Function<void(Low::Util::Handle,
                                                   Low::Util::Name)>
                              p_Observer) const
        {
          Low::Util::ObserverKey l_Key;
          l_Key.handleId = get_id();
          l_Key.observableName = p_Observable.m_Index;

          return Low::Util::observe(l_Key, p_Observer);
        }

        u64 Text::observe(Low::Util::Name p_Observable,
                          Low::Util::Handle p_Observer) const
        {
          Low::Util::ObserverKey l_Key;
          l_Key.handleId = get_id();
          l_Key.observableName = p_Observable.m_Index;

          return Low::Util::observe(l_Key, p_Observer);
        }

        void Text::notify(Low::Util::Handle p_Observed,
                          Low::Util::Name p_Observable)
        {
          // LOW_CODEGEN:BEGIN:CUSTOM:NOTIFY

          if (p_Observable == N(canvas)) {
            set_full_dirty(true);
          }
          if (p_Observable == N(absolute_pixel_position)) {
            mark_align_dirty();
          }
          if (p_Observable == N(absolute_rotation)) {
            mark_align_dirty();
          }
          if (p_Observable == N(absolute_pixel_scale)) {
            mark_format_dirty();
          }
          if (p_Observable == N(absolute_zoom)) {
            mark_align_dirty();
          }
          // LOW_CODEGEN::END::CUSTOM:NOTIFY
        }

        void Text::_notify(Low::Util::Handle p_Observer,
                           Low::Util::Handle p_Observed,
                           Low::Util::Name p_Observable)
        {
          Text l_Text = p_Observer.get_id();
          l_Text.notify(p_Observed, p_Observable);
        }

        Low::Util::List<Low::Renderer::UiDrawCommand> &
        Text::get_draw_commands() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_draw_commands

          // LOW_CODEGEN::END::CUSTOM:GETTER_draw_commands

          return TYPE_SOA(
              Text, draw_commands,
              Low::Util::List<Low::Renderer::UiDrawCommand>);
        }
        void Text::set_draw_commands(
            Low::Util::List<Low::Renderer::UiDrawCommand> &p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_draw_commands

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_draw_commands

          // Set new value
          TYPE_SOA(Text, draw_commands,
                   Low::Util::List<Low::Renderer::UiDrawCommand>) =
              p_Value;

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_draw_commands

          // LOW_CODEGEN::END::CUSTOM:SETTER_draw_commands

          broadcast_observable(N(draw_commands));
        }

        Low::Util::String Text::get_text() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_text

          // LOW_CODEGEN::END::CUSTOM:GETTER_text

          return TYPE_SOA(Text, text, Low::Util::String);
        }
        void Text::set_text(const char *p_Value)
        {
          Low::Util::String l_Val(p_Value);
          set_text(l_Val);
        }

        void Text::set_text(Low::Util::String p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_text
          // LOW_CODEGEN::END::CUSTOM:PRESETTER_text

          if (get_text() != p_Value) {
            // Set dirty flags
            mark_full_dirty();

            // Set new value
            TYPE_SOA(Text, text, Low::Util::String) = p_Value;

            // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_text

            // LOW_CODEGEN::END::CUSTOM:SETTER_text

            broadcast_observable(N(text));
          }
        }

        Low::Renderer::Font Text::get_font() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_font

          // LOW_CODEGEN::END::CUSTOM:GETTER_font

          return TYPE_SOA(Text, font, Low::Renderer::Font);
        }
        void Text::set_font(Low::Renderer::Font p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_font

          if (p_Value == get_font()) {
            return;
          }
          if (get_font().is_alive()) {
            get_font().dereference(get_id());
          }
          // LOW_CODEGEN::END::CUSTOM:PRESETTER_font

          if (get_font() != p_Value) {
            // Set dirty flags
            mark_full_dirty();

            // Set new value
            TYPE_SOA(Text, font, Low::Renderer::Font) = p_Value;

            // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_font

            if (p_Value.is_alive()) {
              p_Value.reference(get_id());
            }
            // LOW_CODEGEN::END::CUSTOM:SETTER_font

            broadcast_observable(N(font));
          }
        }

        Low::Math::Color Text::get_color() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_color

          // LOW_CODEGEN::END::CUSTOM:GETTER_color

          return TYPE_SOA(Text, color, Low::Math::Color);
        }
        void Text::set_color(Low::Math::Color p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_color

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_color

          if (get_color() != p_Value) {
            // Set dirty flags
            mark_align_dirty();

            // Set new value
            TYPE_SOA(Text, color, Low::Math::Color) = p_Value;

            // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_color

            if (p_Value.a < 0.0f) {
              Low::Math::Color l_Color = p_Value;
              p_Value.a = 0.0f;

              TYPE_SOA(Text, color, Low::Math::Color) = l_Color;
            }

            // LOW_CODEGEN::END::CUSTOM:SETTER_color

            broadcast_observable(N(color));
          }
        }

        float Text::get_size() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_size

          // LOW_CODEGEN::END::CUSTOM:GETTER_size

          return TYPE_SOA(Text, size, float);
        }
        void Text::set_size(float p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_size

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_size

          if (get_size() != p_Value) {
            // Set dirty flags
            mark_format_dirty();

            // Set new value
            TYPE_SOA(Text, size, float) = p_Value;

            // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_size

            // LOW_CODEGEN::END::CUSTOM:SETTER_size

            broadcast_observable(N(size));
          }
        }

        TextContentFitOptions Text::get_content_fit_approach() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_content_fit_approach

          // LOW_CODEGEN::END::CUSTOM:GETTER_content_fit_approach

          return TYPE_SOA(Text, content_fit_approach,
                          TextContentFitOptions);
        }
        void
        Text::set_content_fit_approach(TextContentFitOptions p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_content_fit_approach

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_content_fit_approach

          if (get_content_fit_approach() != p_Value) {
            // Set dirty flags
            mark_format_dirty();

            // Set new value
            TYPE_SOA(Text, content_fit_approach,
                     TextContentFitOptions) = p_Value;

            // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_content_fit_approach

            // LOW_CODEGEN::END::CUSTOM:SETTER_content_fit_approach

            broadcast_observable(N(content_fit_approach));
          }
        }

        Low::Util::List<Low::Util::String> &
        Text::get_formatted_text_lines() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_formatted_text_lines
          // LOW_CODEGEN::END::CUSTOM:GETTER_formatted_text_lines

          return TYPE_SOA(Text, formatted_text_lines,
                          Low::Util::List<Low::Util::String>);
        }

        Low::Core::UI::Element Text::get_element() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_element

          // LOW_CODEGEN::END::CUSTOM:GETTER_element

          return TYPE_SOA(Text, element, Low::Core::UI::Element);
        }
        void Text::set_element(Low::Core::UI::Element p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_element

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_element

          // Set new value
          TYPE_SOA(Text, element, Low::Core::UI::Element) = p_Value;

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_element

          // LOW_CODEGEN::END::CUSTOM:SETTER_element

          broadcast_observable(N(element));
        }

        Low::Util::UniqueId Text::get_unique_id() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_unique_id

          // LOW_CODEGEN::END::CUSTOM:GETTER_unique_id

          return TYPE_SOA(Text, unique_id, Low::Util::UniqueId);
        }
        void Text::set_unique_id(Low::Util::UniqueId p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_unique_id

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_unique_id

          // Set new value
          TYPE_SOA(Text, unique_id, Low::Util::UniqueId) = p_Value;

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_unique_id

          // LOW_CODEGEN::END::CUSTOM:SETTER_unique_id

          broadcast_observable(N(unique_id));
        }

        bool Text::is_full_dirty() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_full_dirty

          // LOW_CODEGEN::END::CUSTOM:GETTER_full_dirty

          return TYPE_SOA(Text, full_dirty, bool);
        }
        void Text::toggle_full_dirty()
        {
          set_full_dirty(!is_full_dirty());
        }

        void Text::set_full_dirty(bool p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_full_dirty

          // LOW_CODEGEN::END::CUSTOM:PRESETTER_full_dirty

          // Set new value

          if (p_Value) {
            mark_full_dirty();
          } else {
            TYPE_SOA(Text, full_dirty, bool) = p_Value;
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_full_dirty

          // LOW_CODEGEN::END::CUSTOM:SETTER_full_dirty

          broadcast_observable(N(full_dirty));
        }

        void Text::mark_full_dirty()
        {
          if (!is_full_dirty()) {
            TYPE_SOA(Text, full_dirty, bool) = true;
            // LOW_CODEGEN:BEGIN:CUSTOM:MARK_full_dirty
            ms_Dirty.insert(get_id());
            // LOW_CODEGEN::END::CUSTOM:MARK_full_dirty
          }
        }

        bool Text::is_align_dirty() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_align_dirty
          // LOW_CODEGEN::END::CUSTOM:GETTER_align_dirty

          return TYPE_SOA(Text, align_dirty, bool);
        }
        void Text::toggle_align_dirty()
        {
          set_align_dirty(!is_align_dirty());
        }

        void Text::set_align_dirty(bool p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_align_dirty
          // LOW_CODEGEN::END::CUSTOM:PRESETTER_align_dirty

          // Set new value

          if (p_Value) {
            mark_align_dirty();
          } else {
            TYPE_SOA(Text, align_dirty, bool) = p_Value;
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_align_dirty
          // LOW_CODEGEN::END::CUSTOM:SETTER_align_dirty

          broadcast_observable(N(align_dirty));
        }

        void Text::mark_align_dirty()
        {
          if (!is_align_dirty()) {
            TYPE_SOA(Text, align_dirty, bool) = true;
            // LOW_CODEGEN:BEGIN:CUSTOM:MARK_align_dirty
            ms_Dirty.insert(get_id());
            // LOW_CODEGEN::END::CUSTOM:MARK_align_dirty
          }
        }

        bool Text::is_format_dirty() const
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:GETTER_format_dirty
          // LOW_CODEGEN::END::CUSTOM:GETTER_format_dirty

          return TYPE_SOA(Text, format_dirty, bool);
        }
        void Text::toggle_format_dirty()
        {
          set_format_dirty(!is_format_dirty());
        }

        void Text::set_format_dirty(bool p_Value)
        {
          _LOW_ASSERT(is_alive());

          // LOW_CODEGEN:BEGIN:CUSTOM:PRESETTER_format_dirty
          // LOW_CODEGEN::END::CUSTOM:PRESETTER_format_dirty

          // Set new value

          if (p_Value) {
            mark_format_dirty();
          } else {
            TYPE_SOA(Text, format_dirty, bool) = p_Value;
          }

          // LOW_CODEGEN:BEGIN:CUSTOM:SETTER_format_dirty
          // LOW_CODEGEN::END::CUSTOM:SETTER_format_dirty

          broadcast_observable(N(format_dirty));
        }

        void Text::mark_format_dirty()
        {
          if (!is_format_dirty()) {
            TYPE_SOA(Text, format_dirty, bool) = true;
            // LOW_CODEGEN:BEGIN:CUSTOM:MARK_format_dirty
            ms_Dirty.insert(get_id());
            // LOW_CODEGEN::END::CUSTOM:MARK_format_dirty
          }
        }

        uint32_t Text::create_instance(u32 &p_PageIndex,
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

        u32 Text::create_page()
        {
          const u32 l_Capacity = get_capacity();
          LOW_ASSERT((l_Capacity + ms_PageSize) < LOW_UINT32_MAX,
                     "Could not increase capacity for Text.");

          Low::Util::Instances::Page *l_Page =
              new Low::Util::Instances::Page;
          Low::Util::Instances::initialize_page(
              l_Page, Text::Data::get_size(), ms_PageSize);
          ms_Pages.push_back(l_Page);

          ms_Capacity = l_Capacity + l_Page->size;
          return static_cast<u32>(ms_Pages.size() - 1);
        }

        bool Text::get_page_for_index(const u32 p_Index,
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
    }   // namespace UI
  }     // namespace Core
} // namespace Low
