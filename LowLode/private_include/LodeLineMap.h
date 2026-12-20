#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

namespace Lode {
  struct LineCol
  {
    u32 line;
    u32 col;
  };

  struct LineMap
  {
    explicit LineMap(const Low::Util::StringView p_Code);

    [[nodiscard]] LineCol locate(const u32 p_Offset) const;

  private:
    Low::Util::List<u32> line_starts;
  };
} // namespace Lode