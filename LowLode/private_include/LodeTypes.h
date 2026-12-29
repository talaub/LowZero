#pragma once

#include "LowUtilContainers.h"

#include "LodeOpCodes.h"

#include "LowMath.h"

namespace Lode {
  struct TypeId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const TypeId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const TypeId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  inline constexpr TypeId g_TypeError{0};
  inline constexpr TypeId g_TypeNever{1};
  inline constexpr TypeId g_TypeVoid{2};
  inline constexpr TypeId g_TypeInt{3};
  inline constexpr TypeId g_TypeBool{4};
  inline constexpr TypeId g_TypeFloat{5};

  enum class TypeKind : u8
  {
    Error,
    Never,
    Void,
    Int,
    Bool,
    Float
  };

  struct TypeEntry
  {
    TypeKind kind;
    Low::Util::String name;
    bool has_default;
    u32 slots = 1;
  };

  struct TypeTable
  {
    TypeTable();

    TypeId add(const TypeKind p_Kind,
               const Low::Util::StringView p_Name, bool p_HasDefault,
               const u32 p_Slots);
    const TypeEntry &get(const TypeId p_TypeId) const;
    Low::Util::StringView name(const TypeId p_TypeId) const;

    TypeId find(const Low::Util::StringView p_String) const;

  private:
    Low::Util::List<TypeEntry> entries;
  };

  bool is_assignable(const TypeId p_From, const TypeId p_To);

  enum class Conversion : u8
  {
    None,     // not possible
    Identity, // fits as it is
    IntToFloat
  };

  // The one place that knows which implicit conversions exist
  Conversion find_conversion(const TypeId p_From, const TypeId p_To);

  struct CastEntry
  {
    TypeId from;
    TypeId to;
    bool has_instruction; // false: the bits stay as they are
    Op instruction;
  };

  const CastEntry *find_cast(const TypeId p_From, const TypeId p_To);

} // namespace Lode
