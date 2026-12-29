#include "LodeOperators.h"
#include "LodeTypeId.h"
#include "LodeTypes.h"
#include "LowUtilAssert.h"

namespace Lode {
  static constexpr BinaryOpEntry g_BinaryOps[] = {
      {BinaryOp::Add, g_TypeFloat, g_TypeFloat, g_TypeFloat,
       Op::AddFloat},
      {BinaryOp::Sub, g_TypeFloat, g_TypeFloat, g_TypeFloat,
       Op::SubFloat},
      {BinaryOp::Mul, g_TypeFloat, g_TypeFloat, g_TypeFloat,
       Op::MulFloat},
      {BinaryOp::Div, g_TypeFloat, g_TypeFloat, g_TypeFloat,
       Op::DivFloat},
      {BinaryOp::Less, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::LessFloat},
      {BinaryOp::LessEqual, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::LessEqFloat},
      {BinaryOp::Greater, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::GreaterFloat},
      {BinaryOp::GreaterEqual, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::GreaterEqFloat},
      {BinaryOp::Equals, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::EqFloat},
      {BinaryOp::NotEquals, g_TypeFloat, g_TypeFloat, g_TypeBool,
       Op::NEqFloat},
      {BinaryOp::Add, g_TypeInt, g_TypeInt, g_TypeInt, Op::AddInt},
      {BinaryOp::Sub, g_TypeInt, g_TypeInt, g_TypeInt, Op::SubInt},
      {BinaryOp::Mul, g_TypeInt, g_TypeInt, g_TypeInt, Op::MulInt},
      {BinaryOp::Div, g_TypeInt, g_TypeInt, g_TypeInt, Op::DivInt},
      {BinaryOp::Less, g_TypeInt, g_TypeInt, g_TypeBool, Op::LessInt},
      {BinaryOp::LessEqual, g_TypeInt, g_TypeInt, g_TypeBool,
       Op::LessEqInt},
      {BinaryOp::Greater, g_TypeInt, g_TypeInt, g_TypeBool,
       Op::GreaterInt},
      {BinaryOp::GreaterEqual, g_TypeInt, g_TypeInt, g_TypeBool,
       Op::GreaterEqInt},
      {BinaryOp::Equals, g_TypeInt, g_TypeInt, g_TypeBool,
       Op::EqSlot},
      {BinaryOp::NotEquals, g_TypeInt, g_TypeInt, g_TypeBool,
       Op::NEqSlot},
      {BinaryOp::Equals, g_TypeName, g_TypeName, g_TypeBool,
       Op::EqSlot},
      {BinaryOp::NotEquals, g_TypeName, g_TypeName, g_TypeBool,
       Op::NEqSlot},
      {BinaryOp::NotEquals, g_TypeBool, g_TypeBool, g_TypeBool,
       Op::NEqSlot},
      {BinaryOp::Equals, g_TypeBool, g_TypeBool, g_TypeBool,
       Op::EqSlot},
  };

  static constexpr UnaryOpEntry g_UnaryOps[] = {
      {UnaryOp::Neg, g_TypeInt, g_TypeInt, Op::NegInt},
      {UnaryOp::Neg, g_TypeFloat, g_TypeFloat, Op::NegFloat},
      {UnaryOp::Not, g_TypeInt, g_TypeBool, Op::Not},
      {UnaryOp::Not, g_TypeBool, g_TypeBool, Op::Not},
  };

  BinaryOp to_binary_op(const AssignOp p_Op)
  {
    switch (p_Op) {
    case AssignOp::Add: {
      return BinaryOp::Add;
    }
    case AssignOp::Sub: {
      return BinaryOp::Sub;
    }
    case AssignOp::Mul: {
      return BinaryOp::Mul;
    }
    case AssignOp::Div: {
      return BinaryOp::Div;
    }
    default: {
      _LOW_ASSERT(false);
      return BinaryOp::Add;
    }
    }
  }

  const BinaryOpEntry *find_binary_op(const BinaryOp p_Op,
                                      const TypeId p_Lhs,
                                      const TypeId p_Rhs)
  {
    for (const BinaryOpEntry &i_Entry : g_BinaryOps) {
      if (i_Entry.op == p_Op && i_Entry.lhs == p_Lhs &&
          i_Entry.rhs == p_Rhs) {
        return &i_Entry;
      }
    }
    return nullptr;
  }

  const UnaryOpEntry *find_unary_op(const UnaryOp p_Op,
                                    const TypeId p_Operand)
  {
    for (const UnaryOpEntry &i_Entry : g_UnaryOps) {
      if (i_Entry.op == p_Op && i_Entry.operand == p_Operand) {
        return &i_Entry;
      }
    }
    return nullptr;
  }
} // namespace Lode
