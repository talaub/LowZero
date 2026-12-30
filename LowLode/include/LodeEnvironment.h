#pragma once

#include "LodeNative.h"
#include "LodeTypeTable.h"
#include "LowUtilContainers.h"

namespace Lode {
  struct NativeEntry
  {
    NativeFunction function;
    Low::Util::List<TypeId> parameters;
    TypeId return_type;
  };

  struct FieldDesc
  {
    Low::Util::StringView name;
    TypeId type;
  };

  struct Environment
  {
    void add_function(const Low::Util::StringView p_Name,
                      const Low::Util::List<TypeId> &p_Parameters,
                      const TypeId p_ReturnType,
                      const NativeFn p_Function);

    TypeId add_struct(const Low::Util::StringView p_Name,
                      const Low::Util::List<FieldDesc> &p_Fields);

    Low::Util::List<NativeEntry> functions;
    TypeTable types;
  };
} // namespace Lode