#pragma once

#include "LowUtilContainers.h"

#include "LodeOpCodes.h"
#include "LodeTypeId.h"
#include "LodeTypeTable.h"

#include "LowMath.h"

namespace Lode {

  bool is_assignable(const TypeId p_From, const TypeId p_To);

  enum class Conversion : u8
  {
    None,
    Identity,
    IntToFloat
  };

  // The one place that knows which implicit conversions exist
  Conversion find_conversion(const TypeId p_From, const TypeId p_To);

  struct CastEntry
  {
    TypeId from;
    TypeId to;
    bool has_instruction;
    Op instruction;
  };

  const CastEntry *find_cast(const TypeId p_From, const TypeId p_To);

} // namespace Lode
