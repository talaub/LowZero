#include "LodeTypes.h"

namespace Lode {
  TypeTable::TypeTable()
  {
    add(TypeKind::Error, "<error>", false);
    add(TypeKind::Never, "Never", false);
    add(TypeKind::Void, "void", false);
    add(TypeKind::Int, "int", true);
    add(TypeKind::Bool, "bool", true);
  }

  TypeId TypeTable::add(const TypeKind p_Kind,
                        const Low::Util::StringView p_Name,
                        const bool p_HasDefault)
  {
    TypeId l_Id;
    l_Id.index = static_cast<u32>(entries.size());
    entries.push_back(
        {p_Kind, Low::Util::String(p_Name), p_HasDefault});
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

} // namespace Lode
