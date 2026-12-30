#include "LodeEnvironment.h"
#include "LodeTypeId.h"
#include "LowUtilAssert.h"

namespace Lode {
  void Environment::add_function(
      const Low::Util::StringView p_Name,
      const Low::Util::List<TypeId> &p_Parameters,
      const TypeId p_ReturnType, const NativeFn p_Function)
  {
    for (const NativeEntry &i_Entry : functions) {
      if (i_Entry.function.name == p_Name) {
        if (i_Entry.parameters.size() == p_Parameters.size()) {
          bool i_ParamsMatch = true;
          for (u32 i = 0; i < p_Parameters.size(); ++i) {
            if (p_Parameters[i] != i_Entry.parameters[i]) {
              i_ParamsMatch = false;
              break;
            }
          }

          _LOW_ASSERT(!i_ParamsMatch);
        }
      }
    }

    NativeEntry l_Entry;
    l_Entry.parameters = p_Parameters;
    l_Entry.return_type = p_ReturnType;
    l_Entry.function.name = p_Name;

    l_Entry.function.param_slots = 0;
    for (const TypeId i_Param : p_Parameters) {
      _LOW_ASSERT(types.contains(i_Param));
      l_Entry.function.param_slots += types.get(i_Param).slots;
    }

    _LOW_ASSERT(types.contains(p_ReturnType));
    l_Entry.function.return_slots = types.get(p_ReturnType).slots;
    l_Entry.function.fn = p_Function;

    functions.push_back(l_Entry);
  }

  TypeId
  Environment::add_struct(const Low::Util::StringView p_Name,
                          const Low::Util::List<FieldDesc> &p_Fields)
  {
    Low::Util::List<FieldEntry> l_FieldEntries;
    for (const FieldDesc &i_Field : p_Fields) {
      l_FieldEntries.push_back(
          {Low::Util::String(i_Field.name), i_Field.type, 0});
    }
    return types.add_struct(Low::Util::String(p_Name),
                            l_FieldEntries);
  }
} // namespace Lode