#pragma once

#include "LowMath.h"

namespace Lode {
  enum class Op : u8
  {
    PushConst,
    AddInt,
    SubInt,
    Return,
    LoadLocal,
    StoreLocal,
    Jump,
    JumpZero,
    LessInt,
    Call,
    NativeCall,
    MulInt,
    DivInt,
    NegInt,
    Not,
    Pop,
    EqSlot,
    NEqSlot,
    LessEqInt,
    GreaterInt,
    GreaterEqInt,
    AddFloat,
    SubFloat,
    MulFloat,
    DivFloat,
    NegFloat,
    GreaterFloat,
    GreaterEqFloat,
    LessEqFloat,
    LessFloat,
    EqFloat,
    NEqFloat,
    IntToFloat,
    FloatToInt,
    LoadLocalMulti,
    StoreLocalMulti,
    Extract,
  };
}