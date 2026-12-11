#pragma once

#include "LowUtilApi.h"

#include "LowMath.h"

#include "LowUtilHandle.h"
#include "LowUtilContainers.h"
#include "LowUtilSerialization.h"

#include <cstddef>
#include <memory>
#include <type_traits>
#include <variant>

namespace Low {
  namespace Util {
    // The order matches the alternatives of Variant::Storage
    enum class VariantType
    {
      Bool,
      Int32,
      UInt32,
      UInt64,
      Float,
      UVector2,
      Vector2,
      Vector3,
      Vector4,
      Quaternion,
      Name,
      Handle,
      String,
      EnumValue,
      StructValue,
      ListValue
    };

    // Returns sizeof the corresponding C++ type. String excludes heap
    // data.
    LOW_EXPORT std::size_t variant_type_size(VariantType p_Type);

    // Asserts for unsupported types. UINT8/UINT16 widen to UInt32;
    // ENUM uses Int32.
    LOW_EXPORT VariantType property_type_to_variant_type(
        RTTI::PropertyType::Enum p_PropertyType);

    struct LOW_EXPORT VariantEnum
    {
      int32_t value = 0;
      TypeIdentifier identifier;

      bool operator==(const VariantEnum &p_Other) const;
    };

    // Owns a deep copy of a struct, lifetime handled by the
    // operations registered on its RTTI::StructInfo
    struct LOW_EXPORT VariantStruct
    {
      TypeIdentifier identifier;
      void *data = nullptr;

      VariantStruct() = default;
      VariantStruct(TypeIdentifier p_Identifier,
                    const void *p_Source);
      VariantStruct(const VariantStruct &p_Other);
      VariantStruct(VariantStruct &&p_Other) noexcept;
      VariantStruct &operator=(const VariantStruct &p_Other);
      VariantStruct &operator=(VariantStruct &&p_Other) noexcept;
      ~VariantStruct();

      bool operator==(const VariantStruct &p_Other) const;
    };

    struct VariantList;

    struct VariantListBox
    {
      std::unique_ptr<VariantList> m_List;

      LOW_EXPORT VariantListBox();
      LOW_EXPORT VariantListBox(const VariantListBox &p_Other);
      LOW_EXPORT VariantListBox(VariantListBox &&p_Other) noexcept;
      LOW_EXPORT VariantListBox &
      operator=(const VariantListBox &p_Other);
      LOW_EXPORT VariantListBox &
      operator=(VariantListBox &&p_Other) noexcept;
      LOW_EXPORT ~VariantListBox();

      LOW_EXPORT bool operator==(const VariantListBox &p_Other) const;
    };

    struct LOW_EXPORT Variant
    {
      Variant();
      Variant(bool p_Value);
      Variant(float p_Value);
      Variant(int32_t p_Value);
      Variant(uint32_t p_Value);
      Variant(uint64_t p_Value);
      Variant(Math::UVector2 p_Value);
      Variant(Math::Vector2 p_Value);
      Variant(Math::Vector3 p_Value);
      Variant(Math::Vector4 p_Value);
      Variant(Math::Quaternion p_Value);
      Variant(Handle p_Value);
      Variant(Name p_Value);
      Variant(String p_Value);
      Variant(const Variant &p_Value);
      Variant(Variant &&p_Value) noexcept;

      ~Variant();

      Variant &operator=(const bool p_Value);
      Variant &operator=(const float p_Value);
      Variant &operator=(const int32_t p_Value);
      Variant &operator=(const uint32_t p_Value);
      Variant &operator=(const uint64_t p_Value);
      Variant &operator=(const Math::UVector2 p_Value);
      Variant &operator=(const Math::Vector2 p_Value);
      Variant &operator=(const Math::Vector3 p_Value);
      Variant &operator=(const Math::Vector4 p_Value);
      Variant &operator=(const Math::Quaternion p_Value);
      Variant &operator=(const Name p_Value);
      Variant &operator=(const Handle p_Value);
      Variant &operator=(const String p_Value);
      Variant &operator=(const Variant &p_Value);
      Variant &operator=(Variant &&p_Value) noexcept;

      bool operator==(const Variant &p_Other) const;
      bool operator!=(const Variant &p_Other) const;

      VariantType get_type() const;

      // Resets to the default value of the given type
      void set_type(VariantType p_Type);

      // Which enum / struct / handle type this value is. Empty for
      // everything else. For lists see get_list_element_identity.
      TypeIdentifier get_identity() const;

      // Address of the contained value. For structs the struct
      // itself, for enums the int32 value, for lists the
      // List<Variant>.
      void *get_data();
      const void *get_data() const;

      std::size_t get_size() const;

      List<uint8_t> to_bytes() const;

      void set_handle(Handle p_Value);

      static Variant from_handle(Handle p_Value);

      static Variant make_enum(TypeIdentifier p_Identifier,
                               int32_t p_Value);
      template <typename T> static Variant make_enum(const T p_Value)
      {
        return make_enum(RTTI::EnumTraits<T>::identifier(),
                         static_cast<int32_t>(p_Value));
      }
      int32_t get_enum_value() const;
      template <typename T> T as_enum() const
      {
        return static_cast<T>(get_enum_value());
      }

      static Variant make_struct(TypeIdentifier p_Identifier,
                                 const void *p_Source);
      template <typename T>
      static Variant make_struct(const T &p_Value)
      {
        return make_struct(RTTI::StructTraits<T>::identifier(),
                           &p_Value);
      }
      template <typename T> const T &as_struct() const
      {
        return *static_cast<const T *>(get_data());
      }

      static Variant
      make_list(VariantType p_ElementType,
                TypeIdentifier p_ElementIdentity = TypeIdentifier());
      List<Variant> &get_list();
      const List<Variant> &get_list() const;
      VariantType get_list_element_type() const;
      TypeIdentifier get_list_element_identity() const;

      operator bool() const;
      operator float() const;
      operator int32_t() const;
      operator uint32_t() const;
      operator uint64_t() const;
      operator Math::UVector2() const;
      operator Math::Vector2() const;
      operator Math::Vector3() const;
      operator Math::Vector4() const;
      operator Math::Quaternion() const;
      operator Handle() const;
      operator Name() const;

      bool as_bool() const;
      float as_float() const;
      u32 as_u32() const;
      u64 as_u64() const;
      Math::Vector3 as_vector3() const;
      Name as_name() const;
      String as_string() const;

    private:
      using Storage =
          std::variant<bool, int32_t, uint32_t, uint64_t, float,
                       Math::UVector2, Math::Vector2, Math::Vector3,
                       Math::Vector4, Math::Quaternion, Name, Handle,
                       String, VariantEnum, VariantStruct,
                       VariantListBox>;

      static_assert(
          std::variant_size_v<Storage> ==
              static_cast<std::size_t>(VariantType::ListValue) + 1,
          "Variant storage must match VariantType");

      Storage m_Storage;
    };

    static_assert(std::is_copy_assignable_v<Low::Util::Variant>,
                  "Variant must be copy-assignable");
    static_assert(std::is_copy_constructible_v<Low::Util::Variant>,
                  "Variant must be copy-constructible");
    static_assert(std::is_move_constructible_v<Low::Util::Variant>,
                  "Variant must be move-constructible");
    namespace Serial {
      void LOW_EXPORT serialize_variant(Node &p_Node,
                                        Low::Util::Variant p_Variant);
      Low::Util::Variant LOW_EXPORT deserialize_variant(Node &p_Node);
      bool LOW_EXPORT node_to_variant(const Node &p_Node,
                                      Low::Util::Variant &p_Variant);
      Low::Util::Variant LOW_EXPORT
      node_to_variant(const Node &p_Node);

    } // namespace Serial
  }   // namespace Util
} // namespace Low
