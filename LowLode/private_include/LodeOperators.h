#pragma once

#include "LodeAst.h"
#include "LodeOpCodes.h"
#include "LodeTypes.h"

namespace Lode {
  struct BinaryOpEntry
  {
    BinaryOp op;
    TypeId lhs;
    TypeId rhs;
    TypeId result;
    Op instruction;
  };

  struct UnaryOpEntry
  {
    UnaryOp op;
    TypeId operand;
    TypeId result;
    Op instruction;
  };

  // Only for compound operators, plain Assign has no binary op
  [[nodiscard]] BinaryOp to_binary_op(const AssignOp p_Op);

  [[nodiscard]] const BinaryOpEntry *
  find_binary_op(const BinaryOp p_Op, const TypeId p_Lhs,
                 const TypeId p_Rhs);

  [[nodiscard]] const UnaryOpEntry *
  find_unary_op(const UnaryOp p_Op, const TypeId p_Operand);
} // namespace Lode
