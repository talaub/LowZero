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

  void Vm::start(Fiber &p_Fiber, const u32 p_ChunkIndex)
  {
    const Chunk &l_Chunk = chunks[p_ChunkIndex];

    _LOW_ASSERT((p_Fiber.stack_ptr + l_Chunk.local_count) <
                Fiber::STACK_SIZE);

    Frame l_Frame;
    l_Frame.stack_begin = p_Fiber.stack_ptr;
    l_Frame.chunk_index = p_ChunkIndex;

    for (u16 i = p_Fiber.stack_ptr;
         i < p_Fiber.stack_ptr + l_Chunk.local_count; ++i) {
      p_Fiber.stack[i] = 0;
    }
    p_Fiber.stack_ptr += l_Chunk.local_count;

    p_Fiber.frames.push_back(l_Frame);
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
      case Op::LoadLocal: {
        i_ptr++;
        const u16 i_StackOffset = i_Chunk.parse_u16(i_ptr);
        const u64 i_Value =
            p_Fiber.stack[p_Fiber.cur_frame().stack_begin +
                          i_StackOffset];
        p_Fiber.push_stack(i_Value);
        i_ptr += 2;
        break;
      }
      case Op::StoreLocal: {
        i_ptr++;
        const u16 i_StackOffset = i_Chunk.parse_u16(i_ptr);
        const u64 i_Value = p_Fiber.pop_stack();
        p_Fiber
            .stack[p_Fiber.cur_frame().stack_begin + i_StackOffset] =
            i_Value;
        i_ptr += 2;
        break;
      }
      case Op::Jump: {
        i_ptr++;
        const i16 i_Offset = i_Chunk.parse_i16(i_ptr);
        i_ptr += 2;

        i_ptr += i_Offset;
        break;
      }
      case Op::JumpZero: {
        i_ptr++;
        const i16 i_Offset = i_Chunk.parse_i16(i_ptr);
        i_ptr += 2;

        const u64 i_Value = p_Fiber.pop_stack();
        if (i_Value == 0) {
          i_ptr += i_Offset;
        }

        break;
      }
      case Op::LessInt: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs < rhs));
        break;
      }
      default: {
        LOW_ASSERT(false, "Unsupported OpCode");
      }
      }
    }
  }
} // namespace Lode