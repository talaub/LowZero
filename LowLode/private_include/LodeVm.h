#pragma once

#include "LowUtilContainers.h"
#include "LowMath.h"

#include "LodeChunk.h"

namespace Lode {

  struct Frame
  {
    u32 i_ptr = 0;
    u32 chunk_index = 0;
    u32 stack_begin = 0;
  };

  struct Fiber
  {
    static constexpr u32 STACK_SIZE = 1024;

    Low::Util::Array<u64, STACK_SIZE> stack;
    int stack_ptr = 0;

    Low::Util::List<Frame> frames;

    [[nodiscard]] inline Frame &cur_frame()
    {
      return frames.back();
    }

    void push_stack(const u64 p_Value);
    [[nodiscard]] u64 pop_stack();
  };

  enum class RunResult
  {
    Ok,
    Error,
    Paused
  };

  struct Vm
  {
    Low::Util::List<Chunk> chunks;

    [[nodiscard]] RunResult run(Fiber &p_Fiber);
    void push_frame(Fiber &p_Fiber, const u32 p_ChunkIndex);
  };
} // namespace Lode