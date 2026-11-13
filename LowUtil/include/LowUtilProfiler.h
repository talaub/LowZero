#pragma once

#include "LowUtilApi.h"

#include "LowUtilContainers.h"

#include <stdint.h>

#include <tracy/Tracy.hpp>

#define LOW_PROFILE_CPU() ZoneScoped
#define LOW_PROFILE_CPU_N(name) ZoneScopedN(name)
#define LOW_PROFILE_FRAME() FrameMark
#define LOW_PROFILE_PLOT(n, v) TracyPlot(n, v)

namespace Low {
  namespace Util {
    namespace Profiler {
      struct LOW_EXPORT ScopeSample
      {
        String group;
        String name;
        uint64_t threadId;
        uint32_t depth;
        float startMs;
        float durationMs;
      };

      struct LOW_EXPORT Frame
      {
        uint64_t index;
        float durationMs;
        List<ScopeSample> samples;
      };

      struct LOW_EXPORT Scope
      {
        Scope(const char *p_Group, const char *p_Name);
        ~Scope();

        const char *group;
        const char *name;
        uint64_t start;
        uint32_t depth;
      };

      LOW_EXPORT void track_memory_allocation(String p_Label,
                                              String p_Module,
                                              String p_File,
                                              String p_Function);
      LOW_EXPORT void free_memory_allocation(String p_Label);

      LOW_EXPORT void evaluate_memory_allocation();

      LOW_EXPORT void flip();

      LOW_EXPORT void set_enabled(bool p_Enabled);
      LOW_EXPORT bool is_enabled();
      LOW_EXPORT void clear();
      LOW_EXPORT List<Frame> get_frames();
      LOW_EXPORT Frame get_latest_frame();
    } // namespace Profiler
  }   // namespace Util
} // namespace Low
