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
  const Lode::LabelId l_JumpTarget = l_Builder.create_label();

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::Jump, 1, 4);
  l_Builder.emit_label_offset(l_JumpTarget);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.insert_label(l_JumpTarget);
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
    const Lode::LabelId l_Recurse = l_FuncBuilder.create_label();

    l_FuncBuilder.add_parameter(1);

    l_FuncBuilder.add_return(1);

    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_FuncBuilder.emit_operand_u16(l_Two);
    l_FuncBuilder.emit_op(Lode::Op::LessInt, 1, 3);
    l_FuncBuilder.emit_op(Lode::Op::JumpZero, 1, 4);
    l_FuncBuilder.emit_label_offset(l_Recurse);
    l_FuncBuilder.emit_op(Lode::Op::LoadLocal, 1, 5);
    l_FuncBuilder.emit_operand_u16(0);
    l_FuncBuilder.emit_op(Lode::Op::Return, 1, 3);

    l_FuncBuilder.insert_label(l_Recurse);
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

int add(int x, int y)
{
  return x + y;
}

void add_wrapper(Lode::NativeContext &context)
{
  const int x = static_cast<int>(context.read_arg_slot(0));
  const int y = static_cast<int>(context.read_arg_slot(1));

  const int result = add(x, y);

  context.write_return_slot(0, static_cast<u64>(result));
}

TEST(Vm, NativeCall)
{
  Lode::ChunkBuilder l_MainBuilder;

  const u16 l_Val = l_MainBuilder.add_constant(21);
  const u16 l_Val2 = l_MainBuilder.add_constant(12);

  Lode::Vm vm;

  Lode::NativeFunction l_Native;
  l_Native.name = "add(int, int)";
  l_Native.fn = &add_wrapper;
  l_Native.param_slots = 2;
  l_Native.return_slots = 1;

  const u16 l_NativeIndex = vm.register_native(l_Native);

  {
    l_MainBuilder.add_return(1);
    l_MainBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_MainBuilder.emit_operand_u16(l_Val);
    l_MainBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_MainBuilder.emit_operand_u16(l_Val2);
    l_MainBuilder.emit_op(Lode::Op::NativeCall, 1, 1);
    l_MainBuilder.emit_operand_u16(l_NativeIndex);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  vm.chunks.push_back(l_MainBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Ok);

  const i32 l_MathResult = static_cast<i32>(fiber.pop_stack());

  EXPECT_EQ(l_MathResult, 33);
}

void failing_wrapper(Lode::NativeContext &context)
{
  context.raise_error();
}

TEST(Vm, NativeError)
{
  Lode::ChunkBuilder l_MainBuilder;

  const u16 l_Val = l_MainBuilder.add_constant(21);

  Lode::Vm vm;

  Lode::NativeFunction l_Native;
  l_Native.name = "failing(int)";
  l_Native.fn = &failing_wrapper;
  l_Native.param_slots = 1;
  l_Native.return_slots = 1;

  const u16 l_NativeIndex = vm.register_native(l_Native);

  {
    l_MainBuilder.add_return(1);
    l_MainBuilder.emit_op(Lode::Op::PushConst, 1, 1);
    l_MainBuilder.emit_operand_u16(l_Val);
    l_MainBuilder.emit_op(Lode::Op::NativeCall, 1, 1);
    l_MainBuilder.emit_operand_u16(l_NativeIndex);
    l_MainBuilder.emit_op(Lode::Op::Return, 1, 1);
  }

  vm.chunks.push_back(l_MainBuilder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  const Lode::RunResult l_Result = vm.run(fiber);
  EXPECT_EQ(l_Result, Lode::RunResult::Error);
  EXPECT_EQ(fiber.error.kind, Lode::ErrorKind::Native);
}

// Pushes the values as ints, runs one op on them and returns the top slot
static Lode::RunResult run_op(const Lode::Op p_Op,
                              const Low::Util::List<i32> &p_Values,
                              Lode::Fiber &p_Fiber)
{
  Lode::ChunkBuilder l_Builder;
  l_Builder.add_return(1);

  for (const i32 i_Value : p_Values) {
    const u16 i_Constant = l_Builder.add_constant(
        static_cast<u64>(static_cast<u32>(i_Value)));
    l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
    l_Builder.emit_operand_u16(i_Constant);
  }

  l_Builder.emit_op(p_Op, 1, 1);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());
  vm.push_frame(p_Fiber, 0);

  return vm.run(p_Fiber);
}

TEST(VmOps, BinaryOps)
{
  struct Row
  {
    Lode::Op op;
    i32 lhs;
    i32 rhs;
    // the whole slot: the upper 32 bits must stay zero
    u64 expected;
  };

  const Row l_Rows[] = {
      {Lode::Op::MulInt, 6, 7, 42},
      {Lode::Op::MulInt, 65536, 65536, 0}, // wraps instead of overflowing
      {Lode::Op::MulInt, -3, 4, 0xFFFFFFF4},

      {Lode::Op::DivInt, 42, 6, 7},
      {Lode::Op::DivInt, 7, 2, 3},
      {Lode::Op::DivInt, -7, 2, 0xFFFFFFFD}, // truncates towards zero
      {Lode::Op::DivInt, 5, -1, 0xFFFFFFFB},
      {Lode::Op::DivInt, 0, 5, 0},
      // does not fit an i32, wraps like negation instead of trapping
      {Lode::Op::DivInt, LOW_INT_MIN, -1, 0x80000000},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(static_cast<int>(i_Row.op));
    SCOPED_TRACE(i_Row.lhs);
    SCOPED_TRACE(i_Row.rhs);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_op(i_Row.op, {i_Row.lhs, i_Row.rhs}, l_Fiber),
              Lode::RunResult::Ok);

    EXPECT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(l_Fiber.stack[0], i_Row.expected);
  }
}

TEST(VmOps, Comparisons)
{
  struct Row
  {
    Lode::Op op;
    i32 lhs;
    i32 rhs;
    u64 expected;
  };

  const Row l_Rows[] = {
      {Lode::Op::LessInt, 1, 2, 1},
      {Lode::Op::LessInt, 2, 2, 0},
      {Lode::Op::LessInt, 3, 2, 0},
      // signed: a negative number is smaller than a positive one
      {Lode::Op::LessInt, -1, 1, 1},
      {Lode::Op::LessInt, 1, -1, 0},
      {Lode::Op::LessInt, LOW_INT_MIN, LOW_INT_MAX, 1},

      {Lode::Op::LessEqInt, 1, 2, 1},
      {Lode::Op::LessEqInt, 2, 2, 1},
      {Lode::Op::LessEqInt, 3, 2, 0},
      {Lode::Op::LessEqInt, -5, -5, 1},
      {Lode::Op::LessEqInt, 1, -1, 0},

      {Lode::Op::GreaterInt, 3, 2, 1},
      {Lode::Op::GreaterInt, 2, 2, 0},
      {Lode::Op::GreaterInt, 1, 2, 0},
      {Lode::Op::GreaterInt, 1, -1, 1},
      {Lode::Op::GreaterInt, LOW_INT_MAX, LOW_INT_MIN, 1},

      {Lode::Op::GreaterEqInt, 3, 2, 1},
      {Lode::Op::GreaterEqInt, 2, 2, 1},
      {Lode::Op::GreaterEqInt, 1, 2, 0},
      {Lode::Op::GreaterEqInt, -1, 1, 0},

      {Lode::Op::EqSlot, 5, 5, 1},
      {Lode::Op::EqSlot, 5, 6, 0},
      {Lode::Op::EqSlot, -3, -3, 1},
      {Lode::Op::EqSlot, 0, 0, 1},
      // bools are the slots 0 and 1
      {Lode::Op::EqSlot, 1, 1, 1},
      {Lode::Op::EqSlot, 1, 0, 0},

      {Lode::Op::NEqSlot, 5, 5, 0},
      {Lode::Op::NEqSlot, 5, 6, 1},
      {Lode::Op::NEqSlot, -3, 3, 1},
      {Lode::Op::NEqSlot, 1, 0, 1},
      {Lode::Op::NEqSlot, 0, 0, 0},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(static_cast<int>(i_Row.op));
    SCOPED_TRACE(i_Row.lhs);
    SCOPED_TRACE(i_Row.rhs);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_op(i_Row.op, {i_Row.lhs, i_Row.rhs}, l_Fiber),
              Lode::RunResult::Ok);

    // exactly one slot, and it is a clean 0 or 1
    EXPECT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(l_Fiber.stack[0], i_Row.expected);
  }
}

TEST(VmOps, UnaryOps)
{
  struct Row
  {
    Lode::Op op;
    i32 value;
    u64 expected;
  };

  const Row l_Rows[] = {
      {Lode::Op::NegInt, 5, 0xFFFFFFFB},
      {Lode::Op::NegInt, -5, 5},
      {Lode::Op::NegInt, 0, 0},
      {Lode::Op::NegInt, LOW_INT_MIN, 0x80000000},

      // 1 for zero, 0 for everything else, negative numbers included
      {Lode::Op::Not, 0, 1},
      {Lode::Op::Not, 1, 0},
      {Lode::Op::Not, 5, 0},
      {Lode::Op::Not, -1, 0},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(static_cast<int>(i_Row.op));
    SCOPED_TRACE(i_Row.value);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_op(i_Row.op, {i_Row.value}, l_Fiber),
              Lode::RunResult::Ok);

    EXPECT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(l_Fiber.stack[0], i_Row.expected);
  }
}

TEST(VmOps, DivisionByZeroIsAnError)
{
  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_op(Lode::Op::DivInt, {7, 0}, l_Fiber),
            Lode::RunResult::Error);

  EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::DivideByZero);
  EXPECT_EQ(l_Fiber.error.chunk_index, 0u);
  // two PushConst of three bytes each come first
  EXPECT_EQ(l_Fiber.error.instruction_offset, 6u);
}

TEST(VmOps, ZeroDividedByZeroIsAnError)
{
  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_op(Lode::Op::DivInt, {0, 0}, l_Fiber),
            Lode::RunResult::Error);
  EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::DivideByZero);
}

TEST(VmOps, RunningAFiberThatFailedStaysFailed)
{
  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_op(Lode::Op::DivInt, {7, 0}, l_Fiber),
            Lode::RunResult::Error);

  Lode::Vm l_Vm;
  EXPECT_EQ(l_Vm.run(l_Fiber), Lode::RunResult::Error);
}

TEST(VmOps, PopDropsTheTopValue)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_One = l_Builder.add_constant(1);
  const u16 l_Two = l_Builder.add_constant(2);

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_One);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::Pop, 1, 1);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Lode::Vm vm;
  vm.chunks.push_back(l_Builder.build());

  Lode::Fiber fiber;
  vm.push_frame(fiber, 0);

  EXPECT_EQ(vm.run(fiber), Lode::RunResult::Ok);

  // the 2 is gone, the 1 is what Return hands back
  EXPECT_EQ(fiber.stack_ptr, 1);
  EXPECT_EQ(fiber.stack[0], 1u);
}

TEST(VmOps, OperatorsCompose)
{
  // -(6 * 7) / 2 == -21, then ! of that is 0
  Lode::ChunkBuilder l_Builder;

  const u16 l_Six = l_Builder.add_constant(6);
  const u16 l_Seven = l_Builder.add_constant(7);
  const u16 l_Two = l_Builder.add_constant(2);

  l_Builder.add_return(1);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Six);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Seven);
  l_Builder.emit_op(Lode::Op::MulInt, 1, 1);
  l_Builder.emit_op(Lode::Op::NegInt, 1, 1);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::DivInt, 1, 1);

  // run it twice: once as is, once with a Not on the end
  {
    Lode::ChunkBuilder l_WithReturn = l_Builder;
    l_WithReturn.emit_op(Lode::Op::Return, 1, 1);

    Lode::Vm l_Vm;
    l_Vm.chunks.push_back(l_WithReturn.build());

    Lode::Fiber l_Fiber;
    l_Vm.push_frame(l_Fiber, 0);
    EXPECT_EQ(l_Vm.run(l_Fiber), Lode::RunResult::Ok);
    // -21 truncated towards zero from -42 / 2
    EXPECT_EQ(static_cast<i32>(l_Fiber.stack[0]), -21);
  }

  {
    Lode::ChunkBuilder l_WithNot = l_Builder;
    l_WithNot.emit_op(Lode::Op::Not, 1, 1);
    l_WithNot.emit_op(Lode::Op::Return, 1, 1);

    Lode::Vm l_Vm;
    l_Vm.chunks.push_back(l_WithNot.build());

    Lode::Fiber l_Fiber;
    l_Vm.push_frame(l_Fiber, 0);
    EXPECT_EQ(l_Vm.run(l_Fiber), Lode::RunResult::Ok);
    EXPECT_EQ(l_Fiber.stack[0], 0u);
  }
}
