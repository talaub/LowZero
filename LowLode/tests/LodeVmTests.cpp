#include <gtest/gtest.h>

#include "LodeVm.h"

TEST(Vm, SimpleIntArithmeticAddition)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_16(l_Three);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  fiber.frames.push_back(Lode::Frame());

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 5);
}

TEST(Vm, SimpleIntArithmeticSubtraction)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_16(l_Three);
  l_Builder.emit_op(Lode::Op::SubInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  fiber.frames.push_back(Lode::Frame());

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, -1);
}
