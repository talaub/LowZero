#include "LodeVm.h"

#include "LowUtilAssert.h"

namespace Lode {
  void Fiber::push_stack(const u64 p_Value)
  {
    _LOW_ASSERT(stack_ptr < STACK_SIZE);
    stack[stack_ptr++] = p_Value;
  }

  u64 Fiber::pop_stack()
  {
    _LOW_ASSERT(stack_ptr > 0);

    return stack[--stack_ptr];
  }

  RunResult Vm::run(Fiber &p_Fiber)
  {
    while (true) {
      const Chunk &i_Chunk = chunks[p_Fiber.cur_frame().chunk_index];
      u32 &i_ptr = p_Fiber.cur_frame().i_ptr;

      const Op i_Op = static_cast<Op>(i_Chunk.code[i_ptr]);

      switch (i_Op) {
      case Op::Return: {
        i_ptr++;
        return RunResult::Ok;
      }
      case Op::PushConst: {
        i_ptr++;
        const u16 i_ConstantIndex = i_Chunk.parse_u16(i_ptr);
        p_Fiber.push_stack(i_Chunk.constants[i_ConstantIndex]);
        i_ptr += 2;
        break;
      }
      case Op::AddInt: {
        i_ptr++;
        const u32 rhs = static_cast<u32>(p_Fiber.pop_stack());
        const u32 lhs = static_cast<u32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs + rhs));
        break;
      }
      case Op::SubInt: {
        i_ptr++;
        const u32 rhs = static_cast<u32>(p_Fiber.pop_stack());
        const u32 lhs = static_cast<u32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs - rhs));
        break;
      }
      default: {
        LOW_ASSERT(false, "Unsupported OpCode");
      }
      }
    }
  }
} // namespace Lode