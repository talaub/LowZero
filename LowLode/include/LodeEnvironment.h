#pragma once

#include "LodeNative.h"
#include "LodeTypeId.h"

namespace Lode {
  struct NativeEntry
  {
    NativeFunction function;
    Low::Util::List<TypeId> parameters;
    TypeId return_type;
  };

  struct Environment
  {
    void add_function(const Low::Util::StringView p_Name,
                      const Low::Util::List<TypeId> &p_Parameters,
                      const TypeId p_ReturnType,
                      const NativeFn p_Function);

    Low::Util::List<NativeEntry> functions;
  };
} // namespace Lode