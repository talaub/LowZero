#include "LodeLineMap.h"
#include "LowUtilContainers.h"

namespace Lode {
  LineMap::LineMap(const Low::Util::StringView p_Code)
  {
    line_starts.push_back(0);
    for (u32 i = 0; i < p_Code.size(); ++i) {
      if (p_Code[i] == '\n') {
        line_starts.push_back(i + 1);
      }
    }
  }

  LineCol LineMap::locate(const u32 p_Offset) const
  {
    u32 l_Line = 0;
    while (l_Line + 1 < line_starts.size() &&
           line_starts[l_Line + 1] <= p_Offset) {
      ++l_Line;
    }
    const u32 l_Col = p_Offset - line_starts[l_Line] + 1;

    return {l_Line + 1, l_Col};
  }
} // namespace Lode