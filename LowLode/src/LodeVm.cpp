#include "LodeVm.h"

#include "LodeChunk.h"
#include "LowUtilAssert.h"

namespace Lode {
  u64 NativeContext::read_arg_slot(const u32 p_Slot) const
  {
    _LOW_ASSERT(p_Slot < native.param_slots);

    return fiber.stack[args_start + p_Slot];
  }

  void NativeContext::write_return_slot(const u32 p_Slot,
                                        const u64 p_Value)
  {
    _LOW_ASSERT(p_Slot < native.return_slots);

    fiber.stack[args_start + native.param_slots + p_Slot] = p_Value;
  }

  void NativeContext::raise_error()
  {
    fiber.error.kind = ErrorKind::Native;
  }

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

  u32 Vm::register_native(const NativeFunction &p_Native)
  {
    for (const NativeFunction &i_Native : natives) {
      _LOW_ASSERT(i_Native.name != p_Native.name);
    }
    natives.push_back(p_Native);

    return natives.size() - 1;
  }

  bool Vm::push_frame(Fiber &p_Fiber, const u32 p_ChunkIndex)
  {
    const Chunk &l_Chunk = chunks[p_ChunkIndex];

    const u32 l_ExtraSlots =
        l_Chunk.local_slots - l_Chunk.param_slots;

    if ((p_Fiber.stack_ptr + l_ExtraSlots) >= Fiber::STACK_SIZE) {
      return false;
    }

    if (p_Fiber.frames.size() >= Fiber::MAX_FRAMES) {
      return false;
    }

    Frame l_Frame;
    l_Frame.stack_begin = p_Fiber.stack_ptr - l_Chunk.param_slots;
    l_Frame.chunk_index = p_ChunkIndex;

    for (u32 i = p_Fiber.stack_ptr;
         i < p_Fiber.stack_ptr + l_ExtraSlots; ++i) {
      p_Fiber.stack[i] = 0;
    }
    p_Fiber.stack_ptr += l_ExtraSlots;

    p_Fiber.frames.push_back(l_Frame);

    return true;
  }

  RunResult Vm::run(Fiber &p_Fiber)
  {
    if (p_Fiber.has_error()) {
      return RunResult::Error;
    }
    while (true) {
      const Chunk &i_Chunk = chunks[p_Fiber.cur_frame().chunk_index];
      u32 &i_ptr = p_Fiber.cur_frame().i_ptr;

      const Op i_Op = static_cast<Op>(i_Chunk.code[i_ptr]);

      switch (i_Op) {
      case Op::Return: {
        i_ptr++;
        _LOW_ASSERT(
            (p_Fiber.stack_ptr - p_Fiber.cur_frame().stack_begin) >=
            i_Chunk.return_slots);
        for (u32 i = 0; i < i_Chunk.return_slots; ++i) {
          p_Fiber.stack[p_Fiber.cur_frame().stack_begin + i] =
              p_Fiber
                  .stack[(p_Fiber.stack_ptr - i_Chunk.return_slots) +
                         i];
        }

        p_Fiber.stack_ptr =
            p_Fiber.cur_frame().stack_begin + i_Chunk.return_slots;

        p_Fiber.frames.pop_back();

        if (p_Fiber.frames.empty()) {
          return RunResult::Ok;
        }
        break;
      }
      case Op::PushConst: {
        i_ptr++;
        const u16 i_ConstantIndex = i_Chunk.parse_u16(i_ptr);
        p_Fiber.push_stack(i_Chunk.constants[i_ConstantIndex]);
        i_ptr += 2;
        break;
      }
      case Op::AddFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(float_to_slot(lhs + rhs));
        break;
      }
      case Op::SubFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(float_to_slot(lhs - rhs));
        break;
      }
      case Op::MulFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(float_to_slot(lhs * rhs));
        break;
      }
      case Op::DivFloat: {
        const u32 i_InstOffset = i_ptr;
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());

        if (rhs == 0) {
          p_Fiber.error.kind = ErrorKind::DivideByZero;
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;
          return RunResult::Error;
        }

        p_Fiber.push_stack(float_to_slot(lhs / rhs));
        break;
      }
      case Op::NegFloat: {
        i_ptr++;
        const float operand = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(float_to_slot(-operand));
        break;
      }
      case Op::EqFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs == rhs));
        break;
      }
      case Op::NEqFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs != rhs));
        break;
      }
      case Op::LessFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs < rhs));
        break;
      }
      case Op::LessEqFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs <= rhs));
        break;
      }
      case Op::GreaterFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs > rhs));
        break;
      }
      case Op::GreaterEqFloat: {
        i_ptr++;
        const float rhs = slot_to_float(p_Fiber.pop_stack());
        const float lhs = slot_to_float(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs >= rhs));
        break;
      }
      case Op::IntToFloat: {
        i_ptr++;
        const i32 operand = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(
            float_to_slot(static_cast<float>(operand)));
        break;
      }
      case Op::FloatToInt: {
        const u32 i_InstOffset = i_ptr;
        i_ptr++;
        const float operand = slot_to_float(p_Fiber.pop_stack());

        if (!(operand >= -2147483648.0f && operand < 2147483648.0f)) {
          p_Fiber.error.kind = ErrorKind::InvalidCast;
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;
          return RunResult::Error;
        }

        p_Fiber.push_stack(static_cast<u64>(
            static_cast<u32>(static_cast<i32>(operand))));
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
      case Op::MulInt: {
        i_ptr++;
        const u32 rhs = static_cast<u32>(p_Fiber.pop_stack());
        const u32 lhs = static_cast<u32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs * rhs));
        break;
      }
      case Op::DivInt: {
        const u32 i_InstOffset = i_ptr;
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());

        if (rhs == 0) {
          p_Fiber.error.kind = ErrorKind::DivideByZero;
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;
          return RunResult::Error;
        }

        // INT_MIN / -1 does not fit an i32 and traps on x86, so wrap
        // like negation
        const u32 i_Result = (rhs == -1)
                                 ? (0u - static_cast<u32>(lhs))
                                 : static_cast<u32>(lhs / rhs);
        p_Fiber.push_stack(static_cast<u64>(i_Result));
        break;
      }
      case Op::NegInt: {
        i_ptr++;
        const u32 operand = static_cast<u32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(0u - operand));
        break;
      }
      case Op::Not: {
        i_ptr++;
        const u32 operand = static_cast<u32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(operand == 0 ? 1 : 0));
        break;
      }
      case Op::Pop: {
        i_ptr++;
        p_Fiber.pop_stack();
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
      case Op::LoadLocalMulti: {
        i_ptr++;
        const u16 i_StackOffset = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        const u16 i_Count = i_Chunk.parse_u16(i_ptr);

        for (u16 i = 0; i < i_Count; ++i) {
          const u64 i_Value =
              p_Fiber.stack[p_Fiber.cur_frame().stack_begin +
                            i_StackOffset + i];
          p_Fiber.push_stack(i_Value);
        }
        i_ptr += 2;
        break;
      }
      case Op::StoreLocalMulti: {
        i_ptr++;
        const u16 i_StackOffset = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        const u16 i_Count = i_Chunk.parse_u16(i_ptr);

        for (u16 i = i_Count; i > 0; --i) {
          const u64 i_Value = p_Fiber.pop_stack();
          p_Fiber.stack[p_Fiber.cur_frame().stack_begin +
                        i_StackOffset + i - 1] = i_Value;
        }
        i_ptr += 2;
        break;
      }
      case Op::Extract: {
        i_ptr++;
        const u16 i_Total = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        const u16 i_Offset = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        const u16 i_Count = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;

        const u32 i_Start = p_Fiber.stack_ptr - i_Total;
        for (u32 i = 0; i < i_Count; ++i) {
          p_Fiber.stack[i_Start + i] =
              p_Fiber.stack[i_Start + i_Offset + i];
        }
        p_Fiber.stack_ptr = i_Start + i_Count;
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
      case Op::LessEqInt: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs <= rhs));
        break;
      }
      case Op::GreaterInt: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs > rhs));
        break;
      }
      case Op::GreaterEqInt: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs >= rhs));
        break;
      }
      case Op::EqSlot: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs == rhs));
        break;
      }
      case Op::NEqSlot: {
        i_ptr++;
        const i32 rhs = static_cast<i32>(p_Fiber.pop_stack());
        const i32 lhs = static_cast<i32>(p_Fiber.pop_stack());
        p_Fiber.push_stack(static_cast<u64>(lhs != rhs));
        break;
      }
      case Op::Call: {
        const u32 i_InstOffset = i_ptr;
        i_ptr++;
        const u16 i_ChunkIndex = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        _LOW_ASSERT(i_ChunkIndex < chunks.size());
        if (!push_frame(p_Fiber, static_cast<u32>(i_ChunkIndex))) {
          p_Fiber.error.kind = ErrorKind::StackOverflow;
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;

          return RunResult::Error;
        }
        break;
      }
      case Op::NativeCall: {
        const u32 i_InstOffset = i_ptr;
        i_ptr++;
        const u16 i_NativeIndex = i_Chunk.parse_u16(i_ptr);
        i_ptr += 2;
        _LOW_ASSERT(i_NativeIndex < natives.size());

        NativeContext i_Context(natives[i_NativeIndex], p_Fiber);

        _LOW_ASSERT(p_Fiber.stack_ptr >=
                    i_Context.native.param_slots);

        i_Context.args_start =
            p_Fiber.stack_ptr - i_Context.native.param_slots;

        if (p_Fiber.stack_ptr + i_Context.native.return_slots >
            Fiber::STACK_SIZE) {
          p_Fiber.error.kind = ErrorKind::StackOverflow;
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;

          return RunResult::Error;
        }

        i_Context.native.fn(i_Context);
        if (p_Fiber.has_error()) {
          p_Fiber.error.chunk_index = p_Fiber.cur_frame().chunk_index;
          p_Fiber.error.instruction_offset = i_InstOffset;
          return RunResult::Error;
        }

        for (u32 i = 0; i < i_Context.native.return_slots; ++i) {
          p_Fiber.stack[i_Context.args_start + i] =
              p_Fiber.stack[i_Context.args_start +
                            i_Context.native.param_slots + i];
        }

        p_Fiber.stack_ptr =
            i_Context.args_start + i_Context.native.return_slots;

        break;
      }
      default: {
        LOW_ASSERT(false, "Unsupported OpCode");
      }
      }
    }
  }
} // namespace Lode