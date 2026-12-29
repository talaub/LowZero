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
    // TODO: Change
    l_Entry.function.param_slots = p_Parameters.size();
    // TODO: Hardcoded
    l_Entry.function.return_slots =
        p_ReturnType == g_TypeVoid ? 0 : 1;
    l_Entry.function.fn = p_Function;

    functions.push_back(l_Entry);
  }
} // namespace Lode