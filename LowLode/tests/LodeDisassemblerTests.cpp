#include <gtest/gtest.h>

#include "LodeChunk.h"

TEST(Disassembler, AddsTwoConstants)
{
  // Arrange: build the chunk for "2 + 3"
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::AddInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  // Act
  Low::Util::StringBuilder l_Out;
  Lode::disassemble(l_Builder.build(), l_Out);

  // Assert
  EXPECT_STREQ(l_Out.get().c_str(), "00000  PushConst 0  ; 2\n"
                                    "00003  PushConst 1  ; 3\n"
                                    "00006  AddInt\n"
                                    "00007  Return\n");
}

TEST(Disassembler, ArithmeticAndStackOps)
{
  Lode::ChunkBuilder l_Builder;

  const u16 l_Two = l_Builder.add_constant(2);
  const u16 l_Three = l_Builder.add_constant(3);

  l_Builder.emit_op(Lode::Op::PushConst, 1, 1);
  l_Builder.emit_operand_u16(l_Two);
  l_Builder.emit_op(Lode::Op::PushConst, 1, 5);
  l_Builder.emit_operand_u16(l_Three);
  l_Builder.emit_op(Lode::Op::MulInt, 1, 3);
  l_Builder.emit_op(Lode::Op::DivInt, 1, 3);
  l_Builder.emit_op(Lode::Op::NegInt, 1, 3);
  l_Builder.emit_op(Lode::Op::Not, 1, 3);
  l_Builder.emit_op(Lode::Op::Pop, 1, 3);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Low::Util::StringBuilder l_Out;
  Lode::disassemble(l_Builder.build(), l_Out);

  EXPECT_STREQ(l_Out.get().c_str(), "00000  PushConst 0  ; 2\n"
                                    "00003  PushConst 1  ; 3\n"
                                    "00006  MulInt\n"
                                    "00007  DivInt\n"
                                    "00008  NegInt\n"
                                    "00009  Not\n"
                                    "00010  Pop\n"
                                    "00011  Return\n");
}

TEST(Disassembler, ComparisonOps)
{
  Lode::ChunkBuilder l_Builder;

  l_Builder.emit_op(Lode::Op::LessInt, 1, 1);
  l_Builder.emit_op(Lode::Op::LessEqInt, 1, 1);
  l_Builder.emit_op(Lode::Op::GreaterInt, 1, 1);
  l_Builder.emit_op(Lode::Op::GreaterEqInt, 1, 1);
  l_Builder.emit_op(Lode::Op::EqSlot, 1, 1);
  l_Builder.emit_op(Lode::Op::NEqSlot, 1, 1);
  l_Builder.emit_op(Lode::Op::Return, 1, 1);

  Low::Util::StringBuilder l_Out;
  Lode::disassemble(l_Builder.build(), l_Out);

  EXPECT_STREQ(l_Out.get().c_str(), "00000  LessInt\n"
                                    "00001  LessEqInt\n"
                                    "00002  GreaterInt\n"
                                    "00003  GreaterEqInt\n"
                                    "00004  EqSlot\n"
                                    "00005  NEqSlot\n"
                                    "00006  Return\n");
}
