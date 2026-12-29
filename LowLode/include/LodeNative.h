#pragma once

#include "LowUtilContainers.h"
#include "LowMath.h"

namespace Lode {
  struct NativeFunction;
  struct Fiber;

  struct NativeContext
  {
    NativeContext(const NativeFunction &p_Native, Fiber &p_Fiber)
        : fiber(p_Fiber), native(p_Native)
    {
    }

    [[nodiscard]] u64 read_arg_slot(const u32 p_Slot) const;
    void write_return_slot(const u32 p_Slot, const u64 p_Value);

    Fiber &fiber;
    u32 args_start = 0;
    const NativeFunction &native;

    void raise_error();
  };

  using NativeFn = void (*)(NativeContext &);

  struct NativeFunction
  {
    Low::Util::String name;
    NativeFn fn = nullptr;
    u32 param_slots = 0;
    u32 return_slots = 0;
  };
} // namespace Lode