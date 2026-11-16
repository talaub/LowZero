
#include "LowUtilVariant.h"

#include "LowUtilAssert.h"

#include <cstring>
#include <new>

namespace Low {
  namespace Util {
    static constexpr std::size_t variant_index(const VariantType p_Type)
    {
      return static_cast<std::size_t>(p_Type);
    }

    struct VariantList
    {
      VariantType element_type = VariantType::Int32;
      TypeIdentifier element_identity;
      List<Variant> items;
    };

    std::size_t variant_type_size(VariantType p_Type)
    {
      switch (p_Type) {
      case VariantType::Bool:
        return sizeof(bool);
      case VariantType::Int32:
        return sizeof(int32_t);
      case VariantType::UInt32:
        return sizeof(uint32_t);
      case VariantType::UInt64:
        return sizeof(uint64_t);
      case VariantType::Float:
        return sizeof(float);
      case VariantType::UVector2:
        return sizeof(Math::UVector2);
      case VariantType::Vector2:
        return sizeof(Math::Vector2);
      case VariantType::Vector3:
        return sizeof(Math::Vector3);
      case VariantType::Vector4:
        return sizeof(Math::Vector4);
      case VariantType::Quaternion:
        return sizeof(Math::Quaternion);
      case VariantType::Name:
        return sizeof(Name);
      case VariantType::Handle:
        return sizeof(Handle);
      case VariantType::String:
        return sizeof(String);
      case VariantType::EnumValue:
        return sizeof(int32_t);
      default:
        LOW_ASSERT(false, "Unknown variant type for size query");
        return 0;
      }
    }

    static std::size_t
    variant_element_size(const VariantType p_Type,
                         const TypeIdentifier p_Identity)
    {
      LOW_ASSERT(p_Type != VariantType::ListValue,
                 "Nested lists have no packed size.");

      if (p_Type == VariantType::StructValue) {
        return get_struct_info(p_Identity).size;
      }

      return variant_type_size(p_Type);
    }

    VariantType property_type_to_variant_type(
        RTTI::PropertyType::Enum p_PropertyType)
    {
      switch (p_PropertyType) {
      case RTTI::PropertyType::BOOL:
        return VariantType::Bool;
      case RTTI::PropertyType::INT:
      case RTTI::PropertyType::ENUM:
        return VariantType::Int32;
      case RTTI::PropertyType::UINT8:
      case RTTI::PropertyType::UINT16:
      case RTTI::PropertyType::UINT32:
        return VariantType::UInt32;
      case RTTI::PropertyType::UINT64:
        return VariantType::UInt64;
      case RTTI::PropertyType::FLOAT:
        return VariantType::Float;
      case RTTI::PropertyType::VECTOR2:
        return VariantType::Vector2;
      case RTTI::PropertyType::COLORRGB:
      case RTTI::PropertyType::VECTOR3:
        return VariantType::Vector3;
      case RTTI::PropertyType::COLOR:
      case RTTI::PropertyType::VECTOR4:
        return VariantType::Vector4;
      case RTTI::PropertyType::QUATERNION:
        return VariantType::Quaternion;
      case RTTI::PropertyType::NAME:
        return VariantType::Name;
      case RTTI::PropertyType::HANDLE:
        return VariantType::Handle;
      case RTTI::PropertyType::STRING:
        return VariantType::String;
      default:
        LOW_ASSERT(false,
                   "Property type has no matching variant type");
        return VariantType::Int32;
      }
    }

    bool VariantEnum::operator==(const VariantEnum &p_Other) const
    {
      return value == p_Other.value &&
             static_cast<u64>(identifier) ==
                 static_cast<u64>(p_Other.identifier);
    }

    VariantStruct::VariantStruct(TypeIdentifier p_Identifier,
                                 const void *p_Source)
        : identifier(p_Identifier)
    {
      RTTI::StructInfo &l_Info = get_struct_info(identifier);
      LOW_ASSERT(l_Info.copy_construct && l_Info.destruct,
                 "Struct type has no lifetime operations registered.");

      data = ::operator new(l_Info.size);
      l_Info.copy_construct(data, p_Source);
    }

    VariantStruct::VariantStruct(const VariantStruct &p_Other)
        : identifier(p_Other.identifier)
    {
      if (!p_Other.data) {
        return;
      }

      RTTI::StructInfo &l_Info = get_struct_info(identifier);
      data = ::operator new(l_Info.size);
      l_Info.copy_construct(data, p_Other.data);
    }

    VariantStruct::VariantStruct(VariantStruct &&p_Other) noexcept
        : identifier(p_Other.identifier), data(p_Other.data)
    {
      p_Other.data = nullptr;
    }

    VariantStruct &
    VariantStruct::operator=(const VariantStruct &p_Other)
    {
      if (this == &p_Other) {
        return *this;
      }

      VariantStruct l_Copy(p_Other);
      *this = std::move(l_Copy);
      return *this;
    }

    VariantStruct &VariantStruct::operator=(VariantStruct &&p_Other) noexcept
    {
      if (this == &p_Other) {
        return *this;
      }

      if (data) {
        RTTI::StructInfo &l_Info = get_struct_info(identifier);
        l_Info.destruct(data);
        ::operator delete(data);
      }

      identifier = p_Other.identifier;
      data = p_Other.data;
      p_Other.data = nullptr;
      return *this;
    }

    VariantStruct::~VariantStruct()
    {
      if (data) {
        RTTI::StructInfo &l_Info = get_struct_info(identifier);
        l_Info.destruct(data);
        ::operator delete(data);
      }
    }

    bool VariantStruct::operator==(const VariantStruct &p_Other) const
    {
      if (static_cast<u64>(identifier) !=
          static_cast<u64>(p_Other.identifier)) {
        return false;
      }

      if (!data || !p_Other.data) {
        return data == p_Other.data;
      }

      RTTI::StructInfo &l_Info = get_struct_info(identifier);
      LOW_EXPECT(l_Info.equals != nullptr)
          << "Struct type has a field without operator==, "
             "comparing struct variants is not supported for it.";
      if (!l_Info.equals) {
        return false;
      }

      return l_Info.equals(data, p_Other.data);
    }

    VariantListBox::VariantListBox()
        : m_List(std::make_unique<VariantList>())
    {
    }

    VariantListBox::VariantListBox(const VariantListBox &p_Other)
        : m_List(std::make_unique<VariantList>(*p_Other.m_List))
    {
    }

    VariantListBox::VariantListBox(VariantListBox &&p_Other) noexcept
        : m_List(std::move(p_Other.m_List))
    {
    }

    VariantListBox &
    VariantListBox::operator=(const VariantListBox &p_Other)
    {
      if (this == &p_Other) {
        return *this;
      }

      m_List = std::make_unique<VariantList>(*p_Other.m_List);
      return *this;
    }

    VariantListBox &
    VariantListBox::operator=(VariantListBox &&p_Other) noexcept
    {
      m_List = std::move(p_Other.m_List);
      return *this;
    }

    VariantListBox::~VariantListBox() = default;

    bool VariantListBox::operator==(const VariantListBox &p_Other) const
    {
      if (!m_List || !p_Other.m_List) {
        return m_List == p_Other.m_List;
      }

      return m_List->element_type == p_Other.m_List->element_type &&
             static_cast<u64>(m_List->element_identity) ==
                 static_cast<u64>(p_Other.m_List->element_identity) &&
             m_List->items == p_Other.m_List->items;
    }

    Variant::~Variant() = default;

    Variant::Variant()
        : m_Storage(std::in_place_index<variant_index(VariantType::Int32)>, 0)
    {
    }
    Variant::Variant(bool p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Bool)>, p_Value)
    {
    }
    Variant::Variant(float p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Float)>, p_Value)
    {
    }
    Variant::Variant(int32_t p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Int32)>, p_Value)
    {
    }
    Variant::Variant(uint32_t p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::UInt32)>, p_Value)
    {
    }
    Variant::Variant(uint64_t p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::UInt64)>, p_Value)
    {
    }
    Variant::Variant(Math::UVector2 p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::UVector2)>, p_Value)
    {
    }
    Variant::Variant(Math::Vector2 p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Vector2)>, p_Value)
    {
    }
    Variant::Variant(Math::Vector3 p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Vector3)>, p_Value)
    {
    }
    Variant::Variant(Math::Vector4 p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Vector4)>, p_Value)
    {
    }
    Variant::Variant(Math::Quaternion p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Quaternion)>,
                    p_Value)
    {
    }
    Variant::Variant(Handle p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Handle)>, p_Value)
    {
    }
    Variant::Variant(Name p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::Name)>, p_Value)
    {
    }
    Variant::Variant(String p_Value)
        : m_Storage(std::in_place_index<variant_index(VariantType::String)>, p_Value)
    {
    }
    Variant::Variant(const Variant &p_Value) = default;
    Variant::Variant(Variant &&p_Value) noexcept = default;

    Variant &Variant::operator=(const bool p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Bool)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const float p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Float)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const int32_t p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Int32)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const uint32_t p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::UInt32)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const uint64_t p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::UInt64)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Math::UVector2 p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::UVector2)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Math::Vector2 p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Vector2)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Math::Vector3 p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Vector3)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Math::Vector4 p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Vector4)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Math::Quaternion p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Quaternion)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Name p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Name)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Handle p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Handle)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const String p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::String)>(p_Value);
      return *this;
    }
    Variant &Variant::operator=(const Variant &p_Value) = default;
    Variant &Variant::operator=(Variant &&p_Value) noexcept = default;

    VariantType Variant::get_type() const
    {
      return static_cast<VariantType>(m_Storage.index());
    }

    void Variant::set_type(VariantType p_Type)
    {
      switch (p_Type) {
      case VariantType::Bool:
        m_Storage.emplace<variant_index(VariantType::Bool)>(false);
        break;
      case VariantType::Int32:
        m_Storage.emplace<variant_index(VariantType::Int32)>(0);
        break;
      case VariantType::UInt32:
        m_Storage.emplace<variant_index(VariantType::UInt32)>(0u);
        break;
      case VariantType::UInt64:
        m_Storage.emplace<variant_index(VariantType::UInt64)>(0ull);
        break;
      case VariantType::Float:
        m_Storage.emplace<variant_index(VariantType::Float)>(0.0f);
        break;
      case VariantType::UVector2:
        m_Storage.emplace<variant_index(VariantType::UVector2)>();
        break;
      case VariantType::Vector2:
        m_Storage.emplace<variant_index(VariantType::Vector2)>();
        break;
      case VariantType::Vector3:
        m_Storage.emplace<variant_index(VariantType::Vector3)>();
        break;
      case VariantType::Vector4:
        m_Storage.emplace<variant_index(VariantType::Vector4)>();
        break;
      case VariantType::Quaternion:
        m_Storage.emplace<variant_index(VariantType::Quaternion)>();
        break;
      case VariantType::Name:
        m_Storage.emplace<variant_index(VariantType::Name)>();
        break;
      case VariantType::Handle:
        m_Storage.emplace<variant_index(VariantType::Handle)>();
        break;
      case VariantType::String:
        m_Storage.emplace<variant_index(VariantType::String)>();
        break;
      case VariantType::EnumValue:
        m_Storage.emplace<variant_index(VariantType::EnumValue)>();
        break;
      case VariantType::StructValue:
        m_Storage.emplace<variant_index(VariantType::StructValue)>();
        break;
      case VariantType::ListValue:
        m_Storage.emplace<variant_index(VariantType::ListValue)>();
        break;
      default:
        LOW_ASSERT(false, "Unknown variant type");
        break;
      }
    }

    TypeIdentifier Variant::get_identity() const
    {
      switch (get_type()) {
      case VariantType::EnumValue:
        return std::get<VariantEnum>(m_Storage).identifier;
      case VariantType::StructValue:
        return std::get<VariantStruct>(m_Storage).identifier;
      case VariantType::Handle: {
        const Handle &l_Handle = std::get<Handle>(m_Storage);
        if (Handle::is_registered_type(l_Handle.get_type())) {
          return Handle::identifier(l_Handle.get_type());
        }
        return TypeIdentifier();
      }
      default:
        return TypeIdentifier();
      }
    }

    void *Variant::get_data()
    {
      return std::visit(
          [](auto &p_Value) -> void * {
            using TValue = std::decay_t<decltype(p_Value)>;
            if constexpr (std::is_same_v<TValue, VariantEnum>) {
              return &p_Value.value;
            } else if constexpr (std::is_same_v<TValue,
                                                VariantStruct>) {
              return p_Value.data;
            } else if constexpr (std::is_same_v<TValue,
                                                VariantListBox>) {
              return &p_Value.m_List->items;
            } else {
              return &p_Value;
            }
          },
          m_Storage);
    }

    const void *Variant::get_data() const
    {
      return const_cast<Variant *>(this)->get_data();
    }

    std::size_t Variant::get_size() const
    {
      const VariantType l_Type = get_type();

      if (l_Type == VariantType::StructValue) {
        return variant_element_size(l_Type, get_identity());
      }

      if (l_Type == VariantType::ListValue) {
        const VariantList &l_List =
            *std::get<VariantListBox>(m_Storage).m_List;
        return l_List.items.size() *
               variant_element_size(l_List.element_type,
                                    l_List.element_identity);
      }

      return variant_type_size(l_Type);
    }

    List<uint8_t> Variant::to_bytes() const
    {
      LOW_ASSERT(get_type() != VariantType::String,
                 "Strings can't be converted to raw bytes.");

      List<uint8_t> l_Bytes;
      l_Bytes.resize(get_size());
      if (l_Bytes.empty()) {
        return l_Bytes;
      }

      if (get_type() == VariantType::ListValue) {
        const VariantList &l_List =
            *std::get<VariantListBox>(m_Storage).m_List;
        const std::size_t l_ElementSize = variant_element_size(
            l_List.element_type, l_List.element_identity);

        for (std::size_t i = 0; i < l_List.items.size(); ++i) {
          LOW_ASSERT(l_List.items[i].get_type() == l_List.element_type,
                     "List element type doesn't match the list.");
          memcpy(l_Bytes.data() + i * l_ElementSize,
                 l_List.items[i].get_data(), l_ElementSize);
        }
      } else {
        memcpy(l_Bytes.data(), get_data(), l_Bytes.size());
      }

      return l_Bytes;
    }

    void Variant::set_handle(Handle p_Value)
    {
      m_Storage.emplace<variant_index(VariantType::Handle)>(p_Value);
    }

    Variant Variant::from_handle(Handle p_Value)
    {
      Variant l_Variant;
      l_Variant.set_handle(p_Value);

      return l_Variant;
    }

    Variant Variant::make_enum(TypeIdentifier p_Identifier,
                               int32_t p_Value)
    {
      Variant l_Variant;
      VariantEnum l_Enum;
      l_Enum.value = p_Value;
      l_Enum.identifier = p_Identifier;
      l_Variant.m_Storage.emplace<variant_index(VariantType::EnumValue)>(l_Enum);

      return l_Variant;
    }

    int32_t Variant::get_enum_value() const
    {
      _LOW_ASSERT(get_type() == VariantType::EnumValue);

      return std::get<VariantEnum>(m_Storage).value;
    }

    Variant Variant::make_struct(TypeIdentifier p_Identifier,
                                 const void *p_Source)
    {
      Variant l_Variant;
      l_Variant.m_Storage.emplace<variant_index(VariantType::StructValue)>(
          p_Identifier, p_Source);

      return l_Variant;
    }

    Variant Variant::make_list(VariantType p_ElementType,
                               TypeIdentifier p_ElementIdentity)
    {
      Variant l_Variant;
      VariantListBox &l_Box =
          l_Variant.m_Storage.emplace<variant_index(VariantType::ListValue)>();
      l_Box.m_List->element_type = p_ElementType;
      l_Box.m_List->element_identity = p_ElementIdentity;

      return l_Variant;
    }

    List<Variant> &Variant::get_list()
    {
      _LOW_ASSERT(get_type() == VariantType::ListValue);

      return std::get<VariantListBox>(m_Storage).m_List->items;
    }

    const List<Variant> &Variant::get_list() const
    {
      _LOW_ASSERT(get_type() == VariantType::ListValue);

      return std::get<VariantListBox>(m_Storage).m_List->items;
    }

    VariantType Variant::get_list_element_type() const
    {
      _LOW_ASSERT(get_type() == VariantType::ListValue);

      return std::get<VariantListBox>(m_Storage).m_List->element_type;
    }

    TypeIdentifier Variant::get_list_element_identity() const
    {
      _LOW_ASSERT(get_type() == VariantType::ListValue);

      return std::get<VariantListBox>(m_Storage)
          .m_List->element_identity;
    }

    // The conversions below are lenient on purpose. Older code read the
    // old untagged union, so numeric kinds convert into each other and
    // a Name or Handle reads as its raw index / id.
    Variant::operator bool() const
    {
      switch (get_type()) {
      case VariantType::Bool:
        return std::get<bool>(m_Storage);
      case VariantType::Int32:
        return std::get<int32_t>(m_Storage) != 0;
      case VariantType::UInt32:
        return std::get<uint32_t>(m_Storage) != 0;
      case VariantType::UInt64:
        return std::get<uint64_t>(m_Storage) != 0;
      default:
        LOW_ASSERT(false, "Variant can not be read as bool");
        return false;
      }
    }
    Variant::operator float() const
    {
      switch (get_type()) {
      case VariantType::Float:
        return std::get<float>(m_Storage);
      case VariantType::Int32:
        return static_cast<float>(std::get<int32_t>(m_Storage));
      case VariantType::UInt32:
        return static_cast<float>(std::get<uint32_t>(m_Storage));
      case VariantType::UInt64:
        return static_cast<float>(std::get<uint64_t>(m_Storage));
      default:
        LOW_ASSERT(false, "Variant can not be read as float");
        return 0.0f;
      }
    }
    Variant::operator int32_t() const
    {
      switch (get_type()) {
      case VariantType::Int32:
        return std::get<int32_t>(m_Storage);
      case VariantType::UInt32:
        return static_cast<int32_t>(std::get<uint32_t>(m_Storage));
      case VariantType::UInt64:
        return static_cast<int32_t>(std::get<uint64_t>(m_Storage));
      case VariantType::Bool:
        return std::get<bool>(m_Storage) ? 1 : 0;
      case VariantType::EnumValue:
        return std::get<VariantEnum>(m_Storage).value;
      default:
        LOW_ASSERT(false, "Variant can not be read as int32");
        return 0;
      }
    }
    Variant::operator uint32_t() const
    {
      switch (get_type()) {
      case VariantType::UInt32:
        return std::get<uint32_t>(m_Storage);
      case VariantType::Int32:
        return static_cast<uint32_t>(std::get<int32_t>(m_Storage));
      case VariantType::UInt64:
        return static_cast<uint32_t>(std::get<uint64_t>(m_Storage));
      case VariantType::Name:
        return std::get<Name>(m_Storage).m_Index;
      case VariantType::EnumValue:
        return static_cast<uint32_t>(
            std::get<VariantEnum>(m_Storage).value);
      case VariantType::Bool:
        return std::get<bool>(m_Storage) ? 1u : 0u;
      default:
        LOW_ASSERT(false, "Variant can not be read as uint32");
        return 0;
      }
    }
    Variant::operator uint64_t() const
    {
      switch (get_type()) {
      case VariantType::UInt64:
        return std::get<uint64_t>(m_Storage);
      case VariantType::Handle:
        return std::get<Handle>(m_Storage).get_id();
      case VariantType::UInt32:
        return std::get<uint32_t>(m_Storage);
      case VariantType::Int32:
        return static_cast<uint64_t>(std::get<int32_t>(m_Storage));
      case VariantType::Name:
        return std::get<Name>(m_Storage).m_Index;
      default:
        LOW_ASSERT(false, "Variant can not be read as uint64");
        return 0;
      }
    }
    Variant::operator Math::UVector2() const
    {
      _LOW_ASSERT(get_type() == VariantType::UVector2);

      return std::get<Math::UVector2>(m_Storage);
    }
    Variant::operator Math::Vector2() const
    {
      _LOW_ASSERT(get_type() == VariantType::Vector2);

      return std::get<Math::Vector2>(m_Storage);
    }
    Variant::operator Math::Vector3() const
    {
      _LOW_ASSERT(get_type() == VariantType::Vector3);

      return std::get<Math::Vector3>(m_Storage);
    }
    Variant::operator Math::Vector4() const
    {
      if (get_type() == VariantType::Quaternion) {
        Math::Vector4 l_Value;
        memcpy(&l_Value, &std::get<Math::Quaternion>(m_Storage),
               sizeof(Math::Vector4));
        return l_Value;
      }

      _LOW_ASSERT(get_type() == VariantType::Vector4);

      return std::get<Math::Vector4>(m_Storage);
    }
    Variant::operator Math::Quaternion() const
    {
      if (get_type() == VariantType::Vector4) {
        Math::Quaternion l_Value;
        memcpy(&l_Value, &std::get<Math::Vector4>(m_Storage),
               sizeof(Math::Quaternion));
        return l_Value;
      }

      _LOW_ASSERT(get_type() == VariantType::Quaternion);

      return std::get<Math::Quaternion>(m_Storage);
    }
    Variant::operator Name() const
    {
      if (get_type() == VariantType::UInt32) {
        return Name(std::get<uint32_t>(m_Storage));
      }

      _LOW_ASSERT(get_type() == VariantType::Name);

      return std::get<Name>(m_Storage);
    }
    Variant::operator Handle() const
    {
      if (get_type() == VariantType::UInt64) {
        return Handle(std::get<uint64_t>(m_Storage));
      }

      _LOW_ASSERT(get_type() == VariantType::Handle);

      return std::get<Handle>(m_Storage);
    }

    bool Variant::operator!=(const Variant &p_Other) const
    {
      return !(*this == p_Other);
    }

    bool Variant::operator==(const Variant &p_Other) const
    {
      return m_Storage == p_Other.m_Storage;
    }

    bool Variant::as_bool() const
    {
      return static_cast<bool>(*this);
    }
    float Variant::as_float() const
    {
      return static_cast<float>(*this);
    }
    u32 Variant::as_u32() const
    {
      return static_cast<uint32_t>(*this);
    }
    u64 Variant::as_u64() const
    {
      return static_cast<uint64_t>(*this);
    }
    Math::Vector3 Variant::as_vector3() const
    {
      return static_cast<Math::Vector3>(*this);
    }
    Name Variant::as_name() const
    {
      return static_cast<Name>(*this);
    }
    String Variant::as_string() const
    {
      _LOW_ASSERT(get_type() == VariantType::String);

      return std::get<String>(m_Storage);
    }
  } // namespace Util
} // namespace Low
