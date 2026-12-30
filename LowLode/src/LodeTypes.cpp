#include "LodeTypes.h"
#include "LodeTypeTable.h"

#include "LowUtilAssert.h"

namespace Lode {
  TypeTable::TypeTable()
  {
    add(TypeKind::Error, "<error>", false, 0);
    add(TypeKind::Never, "Never", false, 0);
    add(TypeKind::Void, "void", false, 0);
    add(TypeKind::Int, "int", true, 1);
    add(TypeKind::Bool, "bool", true, 1);
    add(TypeKind::Float, "float", true, 1);
    add(TypeKind::Name, "Name", true, 1);
  }

  TypeId TypeTable::add(const TypeKind p_Kind,
                        const Low::Util::StringView p_Name,
                        const bool p_HasDefault, const u32 p_Slots)
  {
    TypeId l_Id;
    l_Id.index = static_cast<u32>(entries.size());
    entries.push_back(
        {p_Kind, Low::Util::String(p_Name), p_HasDefault, p_Slots});
    return l_Id;
  }

  TypeId
  TypeTable::add_struct(const Low::Util::String &p_Name,
                        const Low::Util::List<FieldEntry> &p_Fields)
  {
    _LOW_ASSERT(!find(p_Name).is_valid());
    _LOW_ASSERT(!p_Fields.empty());

    TypeId l_Id;
    l_Id.index = static_cast<u32>(entries.size());

    TypeEntry l_Entry;
    l_Entry.name = p_Name;
    l_Entry.has_default = true;
    l_Entry.kind = TypeKind::Struct;
    l_Entry.fields = p_Fields;
    l_Entry.slots = 0;

    Low::Util::Set<Low::Util::String> l_FieldNames;

    for (FieldEntry &i_Field : l_Entry.fields) {
      _LOW_ASSERT(l_FieldNames.find(i_Field.name) ==
                  l_FieldNames.end());

      l_FieldNames.insert(i_Field.name);
      i_Field.offset = l_Entry.slots;

      _LOW_ASSERT(i_Field.type.is_valid() &&
                  i_Field.type.index < entries.size());

      const TypeEntry &i_Type = get(i_Field.type);
      _LOW_ASSERT(i_Type.slots > 0);
      l_Entry.slots += i_Type.slots;
      if (!i_Type.has_default) {
        l_Entry.has_default = false;
      }
    }

    entries.push_back(l_Entry);

    return l_Id;
  }

  const TypeEntry &TypeTable::get(const TypeId p_TypeId) const
  {
    return entries[p_TypeId.index];
  }

  Low::Util::StringView TypeTable::name(const TypeId p_TypeId) const
  {
    return entries[p_TypeId.index].name;
  }

  TypeId TypeTable::find(const Low::Util::StringView p_String) const
  {
    for (u32 i = 0; i < entries.size(); ++i) {
      if (entries[i].name == p_String) {
        return TypeId(i);
      }
    }

    return TypeId();
  }

  bool TypeTable::contains(const TypeId p_TypeId) const
  {
    return p_TypeId.is_valid() && p_TypeId.index < entries.size();
  }

  bool is_assignable(const TypeId p_From, const TypeId p_To)
  {
    if (p_From == g_TypeError || p_To == g_TypeError) {
      return true;
    }
    if (p_From == g_TypeNever) {
      return true;
    }
    return p_From == p_To;
  }

  Conversion find_conversion(const TypeId p_From, const TypeId p_To)
  {
    if (is_assignable(p_From, p_To)) {
      return Conversion::Identity;
    }
    if (p_From == g_TypeInt && p_To == g_TypeFloat) {
      return Conversion::IntToFloat;
    }
    return Conversion::None;
  }

  static constexpr CastEntry g_Casts[] = {
      {g_TypeInt, g_TypeFloat, true, Op::IntToFloat},
      {g_TypeFloat, g_TypeInt, true, Op::FloatToInt},
      {g_TypeInt, g_TypeInt, false, {}},
      {g_TypeFloat, g_TypeFloat, false, {}},
  };

  const CastEntry *find_cast(const TypeId p_From, const TypeId p_To)
  {
    for (u32 i = 0; i < sizeof(g_Casts) / sizeof(g_Casts[0]); ++i) {
      if (g_Casts[i].from == p_From && g_Casts[i].to == p_To) {
        return g_Casts + i;
      }
    }

    return nullptr;
  }
} // namespace Lode
