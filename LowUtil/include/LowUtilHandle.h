#pragma once

#include "LowUtilApi.h"

#include <atomic>
#include <cstring>
#include <stdint.h>
#include <chrono>
#include <type_traits>
#include <variant>

#include "LowMath.h"
#include "LowUtilName.h"
#include "LowUtilAssert.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"
#include "LowUtilConcurrency.h"
#include "LowUtilString.h"

// helpers to make a unique identifier
#define CONCAT_IMPL(a, b) a##b
#define CONCAT(a, b) CONCAT_IMPL(a, b)

#ifdef __COUNTER__
#define UNIQUE_NAME(base) CONCAT(base, __COUNTER__)
#else
// fallback: ok unless you create two on the same source line
#define UNIQUE_NAME(base) CONCAT(base, __LINE__)
#endif

#define SINGLE_ARG(...) __VA_ARGS__

#define TYPE_SOA_PTR(type, member, membertype)                       \
  Low::Util::access_property<type, membertype>(                      \
      get_id(), offsetof(type::Data, member))

#define TYPE_SOA(type, member, membertype)                           \
  *Low::Util::access_property<type, membertype>(                     \
      get_id(), offsetof(type::Data, member))

#define ACCESSOR_TYPE_SOA(accessor, type, member, membertype)        \
  *Low::Util::access_property<type, membertype>(                     \
      accessor.get_id(), offsetof(type::Data, member))
#define ACCESSOR_TYPE_SOA_PTR(accessor, type, member, membertype)    \
  Low::Util::access_property<type, membertype>(                      \
      accessor.get_id(), offsetof(type::Data, member))

#define OBSERVABLE_DESTROY N(destroy)

namespace Low {
  namespace Util {
    void LOW_EXPORT resolve_handle_reference_by_unique_id(
        Handle p_Referencer, const Name p_PropertyName,
        const u64 p_UniqueId);
    void LOW_EXPORT resolve_handle_reference_by_name(
        Handle p_Referencer, const Name p_PropertyName,
        const Name p_ReferencedName);

    struct LOW_EXPORT Identifier
    {
      Name module;

      Name name;

      Identifier()
      {
      }

      Identifier(const u64 p_Id)
          : module(static_cast<u32>(p_Id >> 32)),
            name(static_cast<u32>(p_Id))
      {
      }

      Identifier(const Name p_Module, const Name p_Name)
          : module(p_Module), name(p_Name)
      {
      }

      static Identifier from_string(const String p_String)
      {
        List<String> l_Parts;
        StringHelper::split(p_String, ':', l_Parts);
        return Identifier(LOW_NAME(l_Parts[0].c_str()),
                          LOW_NAME(l_Parts[1].c_str()));
      }

      operator u64() const
      {
        const u64 l_Composite =
            (static_cast<u64>(module.m_Index) << 32) |
            static_cast<u64>(name.m_Index);

        return l_Composite;
      }

      operator String() const
      {
        StringBuilder l_Builder;
        return l_Builder.append(module)
            .append(":")
            .append(name)
            .get();
      }

      bool is_valid() const
      {
        return name.is_valid();
      }
    };

    using TypeIdentifier = Identifier;

    struct Variant;
    typedef uint64_t UniqueId;
    namespace Instances {
      struct LOW_EXPORT Slot
      {
        bool m_Occupied;
        uint16_t m_Generation;
      };

      struct LOW_EXPORT Page
      {
        u8 *buffer;
        Slot *slots;
        Mutex mutex;
        u32 size;
      };

      LOW_EXPORT void initialize_buffer(uint8_t **p_Buffer,
                                        size_t p_ElementSize,
                                        size_t p_ElementCount,
                                        Slot **p_Slots);

      LOW_EXPORT void initialize_page(Page *p_Page,
                                      const size_t p_ElementSize,
                                      const size_t p_ElementCount);

      void initialize();
      void cleanup();

    } // namespace Instances

    struct LOW_EXPORT Handle;

    namespace RTTI {
      namespace PropertyType {
        enum Enum
        {
          UNKNOWN,
          COLORRGB,
          COLOR,
          VECTOR2,
          VECTOR3,
          QUATERNION,
          NAME,
          FLOAT,
          UINT8,
          UINT16,
          UINT32,
          UINT64,
          INT,
          BOOL,
          HANDLE,
          SHAPE,
          STRING,
          ENUM,
          VECTOR4,
          STRUCT,
          STRUCT_VARIANT,
          VOID
        };
      }

      namespace ContainerType {
        enum Enum
        {
          NONE,
          LIST,
          SET,
          ENUM_MASK
        };
      }

      typedef Util::Handle *(*LivingInstancesGetter)();

      struct PropertyInfoBase
      {
        Util::Name name;
        u32 type;
        u32 containerType;
        TypeIdentifier handleType;
        bool editorProperty;
        void (*get)(Handle, void *);
        void (*set)(Handle, const void *);
      };

      struct VirtualPropertyInfo : public PropertyInfoBase
      {};

      struct PropertyInfo : public PropertyInfoBase
      {
        u32 dataOffset;
        size_t size;
        void const *(*get_return)(Handle);

        Variant get_variant(Handle);
      };

      struct ParameterInfo
      {
        Name name;
        u32 type;
        u16 handleType;
      };

      struct FunctionInfo
      {
        Name name;
        u32 type;
        u16 handleType;
        List<ParameterInfo> parameters;
      };

      struct TypeInfo
      {
        Name name;
        u16 typeId;
        bool component;
        bool uiComponent;
        Map<Name, PropertyInfo> properties;
        Map<Name, VirtualPropertyInfo> virtualProperties;
        Map<Name, FunctionInfo> functions;
        u32 (*get_capacity)();
        bool (*is_alive)(Handle);
        void (*serialize)(Handle, Serial::Node &);
        Handle (*deserialize)(Serial::Node &, Handle);
        Handle (*duplicate_default)(Handle, Name);
        Handle (*duplicate_component)(Handle, Handle);
        Handle (*make_default)(Name);
        Handle (*make_component)(Handle);
        Handle (*find_by_index)(u32);
        Handle (*find_by_name)(Name);
        void (*post_load)(Handle, Serial::Node &);
        void (*destroy)(Handle);
        LivingInstancesGetter get_living_instances;
        u32 (*get_living_count)();
        void (*notify)(Handle, Handle, Name);
      };

      struct EnumEntryInfo
      {
        Name name;
        u8 value;
      };

      struct EnumInfo
      {
        Name name;
        u16 enumId;
        TypeIdentifier identifier;

        List<EnumEntryInfo> entries;

        Name (*entry_name)(u8);
        u8 (*entry_value)(Name);
      };

      template <typename T> struct EnumTraits;

      template <typename T> struct StructTraits;
      template <typename T> struct StructVariantTraits;

      namespace Detail {
        // operator== of std::variant and the EASTL containers accepts
        // any element type and only fails once instantiated, so look
        // through them at their elements
        template <typename T>
            struct EqualityComparable
            : std::bool_constant <
              requires(const T &p_A, const T &p_B)
        {
          p_A == p_B;
        } > {};

        template <typename... Ts>
        struct EqualityComparable<std::variant<Ts...>>
            : std::bool_constant<(EqualityComparable<Ts>::value &&
                                  ...)>
        {};

        template <typename T, typename TAllocator>
        struct EqualityComparable<eastl::vector<T, TAllocator>>
            : EqualityComparable<T>
        {};

        template <typename T, typename TCompare, typename TAllocator>
        struct EqualityComparable<eastl::set<T, TCompare, TAllocator>>
            : EqualityComparable<T>
        {};

        template <typename K, typename V, typename TCompare,
                  typename TAllocator>
        struct EqualityComparable<
            eastl::map<K, V, TCompare, TAllocator>>
            : std::bool_constant<EqualityComparable<K>::value &&
                                 EqualityComparable<V>::value>
        {};
      } // namespace Detail

      template <typename T>
      inline constexpr bool IsEqualityComparable =
          Detail::EqualityComparable<std::remove_cv_t<T>>::value;

      template <typename T> struct StructOps
      {
        static void default_construct(void *p_Memory)
        {
          new (p_Memory) T();
        }

        static void copy_construct(void *p_Memory,
                                   const void *p_Other)
        {
          new (p_Memory) T(*static_cast<const T *>(p_Other));
        }

        static void destruct(void *p_Memory)
        {
          static_cast<T *>(p_Memory)->~T();
        }

        static void assign(void *p_Self, const void *p_Other)
        {
          *static_cast<T *>(p_Self) =
              *static_cast<const T *>(p_Other);
        }
      };

      struct StructFieldInfo
      {
        Name name;
        u32 type;
        ContainerType::Enum container = ContainerType::NONE;
        TypeIdentifier referenced_type;
        String as_type;
        size_t offset;
        void *getter;
        void *setter;
        void *scripting_getter = nullptr;
        void *scripting_setter = nullptr;
        String scripting_get_type;
        String scripting_set_type;
        bool hide_editor = false;
      };

      struct StructInfo
      {
        Name name;
        u16 structId;
        TypeIdentifier identifier;
        size_t size = 0;
        void (*serialize)(Low::Util::Serial::Node &,
                          void *) = nullptr;
        void (*deserialize)(const Low::Util::Serial::Node &,
                            void *) = nullptr;

        void (*default_construct)(void *p_Memory) = nullptr;
        void (*copy_construct)(void *p_Memory,
                               const void *p_Other) = nullptr;
        void (*destruct)(void *p_Memory) = nullptr;
        void (*assign)(void *p_Self, const void *p_Other) = nullptr;
        // Null if a field type has no operator==
        bool (*equals)(const void *p_A, const void *p_B) = nullptr;

        List<StructFieldInfo> fields;

        bool has_field(const Name p_Name) const
        {
          for (const StructFieldInfo &i_Field : fields) {
            if (i_Field.name == p_Name) {
              return true;
            }
          }

          return false;
        }

        const StructFieldInfo &
        find_field_by_name_checked(const Name p_Name) const
        {
          for (const StructFieldInfo &i_Field : fields) {
            if (i_Field.name == p_Name) {
              return i_Field;
            }
          }

          LOW_ASSERT_MSG(false) << "Failed to find field '" << p_Name
                                << "' of struct type '" << identifier
                                << "'." << LOW_LOG_END;

          return fields[0];
        }
      };

      struct StructVariantInfo
      {
        using Instance = std::unique_ptr<void, void (*)(void *)>;

        Name name;
        TypeIdentifier identifier;
        List<TypeIdentifier> struct_identifiers;

        // Instance pointers must address a live variant of this type.
        TypeIdentifier (*instance_type)(const void *) = nullptr;
        // Borrows the active alternative until it is replaced.
        void *(*data_ptr)(void *) = nullptr;
        bool (*emplace_by_identifier)(void *,
                                      TypeIdentifier) = nullptr;
        Instance (*create_by_identifier)(TypeIdentifier) = nullptr;
      };
    } // namespace RTTI

    struct LOW_EXPORT Handle
    {
      union
      {
        uint64_t m_Id;

        struct
        {
          uint32_t m_Index;
          uint16_t m_Generation;
          uint16_t m_Type;
        } m_Data;
      };

      Handle();
      Handle(u64 p_Id);

      bool operator==(const Handle &p_Other) const;
      bool operator!=(const Handle &p_Other) const;
      bool operator<(const Handle &p_Other) const;

      Handle &operator=(u64 p_Id)
      {
        m_Id = p_Id;
        return *this;
      }

      // copy/move (keep defaults)
      Handle(const Handle &) = default;
      Handle(Handle &&) noexcept = default;
      Handle &operator=(const Handle &) = default;
      Handle &operator=(Handle &&) noexcept = default;

      // implicit conversion to u64
      constexpr operator u64() const noexcept
      {
        return m_Id;
      }

      uint64_t get_id() const;

      uint32_t get_index() const;
      uint16_t get_generation() const;
      uint16_t get_type() const;

      bool is_registered_type() const;

      static bool is_registered_type(u16 p_TypeId);
      static bool
      is_registered_type(const TypeIdentifier p_TypeIdentifier);
      static RTTI::TypeInfo &get_type_info(u16 p_TypeId);
      static RTTI::TypeInfo &
      get_type_info(const TypeIdentifier p_TypeIdentifier);
      static List<uint16_t> &get_component_types();

      static void
      fill_variants(Util::Handle p_Handle,
                    Util::RTTI::PropertyInfo &p_PropertyInfo,
                    Util::Map<Util::Name, Util::Variant> &p_Variants);

      bool generic_alive_check() const;

      const char *debug_string() const;
      const char *debug_type_string() const;
      const char *debug_liveness_string() const;
      const char *debug_name_string() const;

      const static u64 DEAD;

      [[nodiscard]] static u16
      type_id(const TypeIdentifier p_Identifier);
      [[nodiscard]] static TypeIdentifier identifier(const u16 p_Id);

    protected:
      [[nodiscard]] static u16
      register_type_info(const TypeIdentifier p_Identifier,
                         RTTI::TypeInfo &p_TypeInfo);
    };

    u16 LOW_EXPORT register_struct_info(
        TypeIdentifier p_Identifier, RTTI::StructInfo &p_StructInfo);
    LOW_EXPORT bool
    is_struct_registered(const TypeIdentifier p_Identifier);
    LOW_EXPORT RTTI::StructInfo &get_struct_info(u16 p_StructId);
    LOW_EXPORT RTTI::StructInfo &
    get_struct_info(TypeIdentifier p_Identifier);
    LOW_EXPORT List<u16> &get_struct_ids();
    u16 LOW_EXPORT get_struct_id(TypeIdentifier p_Identifier);
    LOW_EXPORT TypeIdentifier struct_identifier(u16 p_StructId);

    void LOW_EXPORT register_struct_variant_info(
        const TypeIdentifier p_Identifier,
        const RTTI::StructVariantInfo &p_StructVariantInfo);
    LOW_EXPORT RTTI::StructVariantInfo &
    get_struct_variant_info(const TypeIdentifier p_Identifier);
    LOW_EXPORT bool
    is_struct_variant_registered(const TypeIdentifier p_Identifier);

    void LOW_EXPORT register_enum_info(u16 p_EnumId,
                                       RTTI::EnumInfo &p_EnumInfo);
    u16 LOW_EXPORT register_enum_info(TypeIdentifier p_Identifier,
                                      RTTI::EnumInfo &p_EnumInfo);
    LOW_EXPORT RTTI::EnumInfo &get_enum_info(u16 p_EnumId);
    LOW_EXPORT RTTI::EnumInfo &
    get_enum_info(TypeIdentifier p_Identifier);
    LOW_EXPORT List<u16> &get_enum_ids();
    u16 LOW_EXPORT get_enum_id(TypeIdentifier p_Identifier);
    LOW_EXPORT TypeIdentifier enum_identifier(u16 p_EnumId);

    UniqueId LOW_EXPORT generate_unique_id(Handle p_Handle);
    void LOW_EXPORT register_unique_id(UniqueId p_UniqueId,
                                       Handle p_Handle);
    void LOW_EXPORT remove_unique_id(UniqueId p_UniqueId);

    Handle LOW_EXPORT find_handle_by_unique_id(UniqueId p_UniqueId);

    template <class T, class M>
    inline M *access_property(T p_Handle, const size_t p_MemberOffset)
    {
      u32 l_PageIndex = 0;
      u32 l_SlotIndex = 0;
      _LOW_ASSERT(T::get_page_for_index(p_Handle.m_Data.m_Index,
                                        l_PageIndex, l_SlotIndex));

      /*
      LOW_LOG_DEBUG << "ACCESS index: " << p_Handle.m_Data.m_Index
                    << " got page: " << l_PageIndex
                    << " and slot: " << l_SlotIndex << LOW_LOG_END;
                    */
      Low::Util::Instances::Page *l_Page = T::ms_Pages[l_PageIndex];
      /*
      LOW_LOG_DEBUG << "Memberoffset: " << p_MemberOffset
                    << LOW_LOG_END;
      LOW_LOG_DEBUG << "Membersize: " << sizeof(M) << LOW_LOG_END;
      LOW_LOG_DEBUG << "PageSize: " << l_Page->size << LOW_LOG_END;
      LOW_LOG_DEBUG << "Bufferoffset: "
                    << (p_MemberOffset * l_Page->size) +
                           (l_SlotIndex * sizeof(M))
                    << LOW_LOG_END;
      LOW_LOG_DEBUG << "-------------------" << LOW_LOG_END;
      */
      return (M *)&(l_Page->buffer[(p_MemberOffset * l_Page->size) +
                                   (l_SlotIndex * sizeof(M))]);
    }

    namespace Serial {
      void LOW_EXPORT serialize_handle(Node &p_Node, Handle p_Handle);
      Handle LOW_EXPORT deserialize_handle(Node &p_Node);

      template <> struct Converter<TypeIdentifier, void>
      {
        static Node encode(const TypeIdentifier &v)
        {
          Node n;
          n = (String)v;
          return n;
        }
        static bool decode(const Node &n, TypeIdentifier &out)
        {
          TypeIdentifier l_Ident =
              TypeIdentifier::from_string(n.as<String>());
          memcpy(&out, &l_Ident, sizeof(TypeIdentifier));
          return true;
        }
      };
    } // namespace Serial
  }   // namespace Util
} // namespace Low
