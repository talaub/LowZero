#include "LodeOperators.h"

namespace Lode {
  static constexpr BinaryOpEntry g_BinaryOps[] = {
      {BinaryOp::Add, g_TypeInt, g_TypeInt, g_TypeInt, Op::AddInt},
      {BinaryOp::Sub, g_TypeInt, g_TypeInt, g_TypeInt, Op::SubInt},
      {BinaryOp::Mul, g_TypeInt, g_TypeInt, g_TypeInt, Op::MulInt},
      {BinaryOp::Div, g_TypeInt, g_TypeInt, g_TypeInt, Op::DivInt},
  };

  static constexpr UnaryOpEntry g_UnaryOps[] = {
      {UnaryOp::Neg, g_TypeInt, g_TypeInt, Op::NegInt},
      {UnaryOp::Not, g_TypeInt, g_TypeBool, Op::Not},
      {UnaryOp::Not, g_TypeBool, g_TypeBool, Op::Not},
  };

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
