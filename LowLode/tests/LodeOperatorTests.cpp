#include <gtest/gtest.h>

#include "LodeOperators.h"

TEST(Operators, BinaryLookup)
{
  struct Row
  {
    Lode::BinaryOp op;
    Lode::Op instruction;
  };

  const Row l_Rows[] = {
      {Lode::BinaryOp::Add, Lode::Op::AddInt},
      {Lode::BinaryOp::Sub, Lode::Op::SubInt},
      {Lode::BinaryOp::Mul, Lode::Op::MulInt},
      {Lode::BinaryOp::Div, Lode::Op::DivInt},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(static_cast<int>(i_Row.op));

    const Lode::BinaryOpEntry *l_Entry = Lode::find_binary_op(
        i_Row.op, Lode::g_TypeInt, Lode::g_TypeInt);

    ASSERT_NE(l_Entry, nullptr);
    EXPECT_EQ(l_Entry->result, Lode::g_TypeInt);
    EXPECT_EQ(l_Entry->instruction, i_Row.instruction);
  }
}

TEST(Operators, BinaryLookupMissesOtherTypes)
{
  EXPECT_EQ(Lode::find_binary_op(Lode::BinaryOp::Add, Lode::g_TypeInt,
                                 Lode::g_TypeBool),
            nullptr);
  EXPECT_EQ(Lode::find_binary_op(Lode::BinaryOp::Add, Lode::g_TypeBool,
                                 Lode::g_TypeBool),
            nullptr);
  // Error is the checker's business, the table knows nothing about it
  EXPECT_EQ(Lode::find_binary_op(Lode::BinaryOp::Add, Lode::g_TypeError,
                                 Lode::g_TypeInt),
            nullptr);
}

TEST(Operators, UnaryLookup)
{
  struct Row
  {
    Lode::UnaryOp op;
    Lode::TypeId operand;
    Lode::TypeId result;
    Lode::Op instruction;
  };

  const Row l_Rows[] = {
      {Lode::UnaryOp::Neg, Lode::g_TypeInt, Lode::g_TypeInt,
       Lode::Op::NegInt},
      {Lode::UnaryOp::Not, Lode::g_TypeInt, Lode::g_TypeBool,
       Lode::Op::Not},
      {Lode::UnaryOp::Not, Lode::g_TypeBool, Lode::g_TypeBool,
       Lode::Op::Not},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(static_cast<int>(i_Row.op));

    const Lode::UnaryOpEntry *l_Entry =
        Lode::find_unary_op(i_Row.op, i_Row.operand);

    ASSERT_NE(l_Entry, nullptr);
    EXPECT_EQ(l_Entry->result, i_Row.result);
    EXPECT_EQ(l_Entry->instruction, i_Row.instruction);
  }
}

TEST(Operators, UnaryLookupMissesOtherTypes)
{
  EXPECT_EQ(Lode::find_unary_op(Lode::UnaryOp::Neg, Lode::g_TypeBool),
            nullptr);
  EXPECT_EQ(Lode::find_unary_op(Lode::UnaryOp::Not, Lode::g_TypeVoid),
            nullptr);
}
