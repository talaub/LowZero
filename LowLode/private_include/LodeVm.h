#pragma once

#include "LowUtilContainers.h"
#include "LowMath.h"

#include "LodeChunk.h"
#include "LodeNative.h"

namespace Lode {

  struct Frame
  {
    u32 i_ptr = 0;
    u32 chunk_index = 0;
    u32 stack_begin = 0;
  };

  enum class ErrorKind
  {
    None,
    StackOverflow,
    Native,
    DivideByZero,
    InvalidCast
  };

  struct Error
  {
    ErrorKind kind = ErrorKind::None;
    u32 chunk_index = 0;
    u32 instruction_offset = 0;
  };

  struct Fiber
  {
    static constexpr u32 STACK_SIZE = 1024;
    static constexpr u32 MAX_FRAMES = 1024;

    Error error;

    Low::Util::Array<u64, STACK_SIZE> stack;
    int stack_ptr = 0;

    Low::Util::List<Frame> frames;

    [[nodiscard]] inline Frame &cur_frame()
    {
      return frames.back();
    }

    void push_stack(const u64 p_Value);
    u64 pop_stack();

    [[nodiscard]] inline bool has_error() const
    {
      return error.kind != ErrorKind::None;
    }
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
    Low::Util::List<NativeFunction> natives;

    [[nodiscard]] u32 register_native(const NativeFunction &p_Native);

    [[nodiscard]] RunResult run(Fiber &p_Fiber);
    bool push_frame(Fiber &p_Fiber, const u32 p_ChunkIndex);
  };

} // namespace Lode