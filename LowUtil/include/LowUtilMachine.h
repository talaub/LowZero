#pragma once

#include "LowUtilApi.h"
#include "LowUtilContainers.h"

#include "LowMath.h"

namespace Low {
  namespace Util {
    namespace Machine {
      struct OsInfo
      {
        String name;
        String version;
        u32 build = 0;
        String displayVersion;
      };

      struct CpuInfo
      {
        String name;
        u32 logicalCores = 0;
      };

      struct DisplayInfo
      {
        u32 width = 0;
        u32 height = 0;
        u32 refreshRate = 0;
        bool primary = false;
      };

      LOW_EXPORT OsInfo get_os_info();
      LOW_EXPORT CpuInfo get_cpu_info();
      LOW_EXPORT u64 get_total_ram_bytes();
      LOW_EXPORT List<DisplayInfo> get_displays();
    } // namespace Machine
  } // namespace Util
} // namespace Low
