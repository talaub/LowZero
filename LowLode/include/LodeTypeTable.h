#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

#include "LodeTypeId.h"

namespace Lode {
  enum class TypeKind : u8
  {
    Error,
    Never,
    Void,
    Int,
    Bool,
    Float,
    Name,
    Struct
  };

  struct FieldEntry
  {
    Low::Util::String name;
    TypeId type;
    u32 offset;
  };

  struct TypeEntry
  {
    TypeKind kind;
    Low::Util::String name;
    bool has_default;
    u32 slots = 1;
    Low::Util::List<FieldEntry> fields;
  };

  struct TypeTable
  {
    TypeTable();

    TypeId add(const TypeKind p_Kind,
               const Low::Util::StringView p_Name, bool p_HasDefault,
               const u32 p_Slots);

    TypeId add_struct(const Low::Util::String &p_Name,
                      const Low::Util::List<FieldEntry> &p_Fields);

    const TypeEntry &get(const TypeId p_TypeId) const;
    Low::Util::StringView name(const TypeId p_TypeId) const;

    TypeId find(const Low::Util::StringView p_String) const;

    bool contains(const TypeId p_TypeId) const;

  private:
    Low::Util::List<TypeEntry> entries;
  };
} // namespace Lode