#include <gtest/gtest.h>

#include "LodeVm.h"

TEST(Vm, SimpleIntArithmeticAddition)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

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

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::SubInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, -1);
}

TEST(Vm, LocalTest)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::StoreLocal, 1, 5);
  l_Builder.emit_operand_u16(0);
  l_Builder.emit_op(Lode::Op::LoadLocal, 1, 5);
  l_Builder.emit_operand_u16(0);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());
  const i32 l_Local = static_cast<i32>(fiber.stack[0]);

  EXPECT_EQ(l_Local, 2);
  EXPECT_EQ(l_MathResult, 2);
}

TEST(Vm, Jump)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);
  const u16 l_Four = l_Builder.add_constant(4);

  const i16 l_Offset = 1;

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::Jump, 1, 4);
  l_Builder.emit_operand_i16(l_Offset);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Four);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 7);
}

TEST(Vm, JumpLabels)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);
  const u16 l_Four = l_Builder.add_constant(4);

  const i16 l_Offset = 1;

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::Jump, 1, 4);
  l_Builder.emit_label_offset("JumpTarget");
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.insert_label("JumpTarget");
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Four);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);

  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 7);
}

TEST(Vm, CallDouble)
{
  Lode::ChunkBuilder l_FuncBuilder;
  Lode::ChunkBuilder l_MainBuilder;

  const u16 l_Val = l_MainBuilder.add_constant(21);

  {
    l_FuncBuilder.add_parameter(1);

    l_FuncBuilder.add_return(1);

    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::AddInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);
  }

  {
    l_MainBuilder.add_return(1);
    l_MainBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_MainBuilder.emit_operand_u16(l_Val);
    l_MainBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_MainBuilder.emit_operand_u16(1);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  Lode::Vm vm;
  vm.chunks.push_back(l_MainBuilder.build());
  vm.chunks.push_back(l_FuncBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 42);
}

TEST(Vm, PairReturn)
{
  Lode::ChunkBuilder l_FuncBuilder;
  Lode::ChunkBuilder l_MainBuilder;

  const u16 l_Val = l_FuncBuilder.add_constant(21);
  const u16 l_Val2 = l_FuncBuilder.add_constant(-30);

  {
    l_FuncBuilder.add_return(2);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_Val);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_Val2);
    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);
  }

  {
    l_MainBuilder.add_return(2);
    l_MainBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_MainBuilder.emit_operand_u16(1);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  Lode::Vm vm;
  vm.chunks.push_back(l_MainBuilder.build());
  vm.chunks.push_back(l_FuncBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_Result2 = static_cast<i32>(fiber.pop_stack());
  const i32 l_Result1 = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_Result1, 21);
  EXPECT_EQ(l_Result2, -30);
}

TEST(Vm, Fib)
{
  Lode::ChunkBuilder l_FuncBuilder;
  Lode::ChunkBuilder l_MainBuilder;

  const u16 l_Val = l_MainBuilder.add_constant(10);

  const u16 l_Two = l_FuncBuilder.add_constant(2);
  const u16 l_One = l_FuncBuilder.add_constant(1);

  {
    l_FuncBuilder.add_parameter(1);

    l_FuncBuilder.add_return(1);

    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_Two);
    l_FuncBuilder.emit_op(Lode::Op::LessInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::JumpZero, 1, 4);
    l_FuncBuilder.emit_label_offset("recurse");
    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);

    l_FuncBuilder.insert_label("recurse");
    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_One);
    l_FuncBuilder.emit_op(Lode::Op::SubInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_FuncBuilder.emit_operand_u16(1);

    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_Two);
    l_FuncBuilder.emit_op(Lode::Op::SubInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_FuncBuilder.emit_operand_u16(1);

    l_FuncBuilder.emit_op(Lode::Op::AddInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);
  }

  {
    l_MainBuilder.add_return(1);
    l_MainBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_MainBuilder.emit_operand_u16(l_Val);
    l_MainBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_MainBuilder.emit_operand_u16(1);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  Lode::Vm vm;
  vm.chunks.push_back(l_MainBuilder.build());
  vm.chunks.push_back(l_FuncBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 55);
}

TEST(Vm, InfiniteRecursion)
{
  Lode::ChunkBuilder l_FuncBuilder;
  Lode::ChunkBuilder l_MainBuilder;

  {
    l_FuncBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_FuncBuilder.emit_operand_u16(1);

    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);
  }

  {
    l_MainBuilder.emit_op(Lode::Op::Call, 1, 1);
    l_MainBuilder.emit_operand_u16(1);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  Lode::Vm vm;
  vm.chunks.push_back(l_MainBuilder.build());
  vm.chunks.push_back(l_FuncBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Error);
}
