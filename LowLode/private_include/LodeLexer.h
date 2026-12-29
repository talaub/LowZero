#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

#include "LodeDiagnostics.h"

namespace Lode {
  enum class TokenKind : u8
  {
    Unknown,
    Identifier,
    OpAssign,
    KwVal,
    KwVar,
    KwFunc,
    KwTrue,
    KwFalse,
    KwNone,
    Colon,
    ParenLeft,
    ParenRight,
    CurlyBraceLeft,
    CurlyBraceRight,
    KwIf,
    KwFor,
    KwWhile,
    OpEquals,
    OpNotEquals,
    Semicolon,
    IntLiteral,
    FloatLiteral,
    EndOfFile,
    KwReturn,
    OpNot,
    Dot,
    Comma,
    OpAdd,
    OpSub,
    OpMul,
    OpDiv,
    Arrow,
    OpInc,
    OpDec,
    OpLess,
    OpLessEqual,
    OpGreater,
    OpGreaterEqual,
    KwElse,
    OpAddAssign,
    OpSubAssign,
    OpMulAssign,
    OpDivAssign,
    KwContinue,
    KwBreak,
    OpOr,
    OpAnd,
    NameLiteral
  };

  struct Token
  {
    TokenKind kind = TokenKind::Unknown;

    u32 start = 0;
    u32 length = 0;

    u32 line = 1;
    u32 col = 1;

    bool first_on_line = false;

    inline bool initialized() const
    {
      return kind != TokenKind::Unknown;
    }

    inline u32 end() const
    {
      return start + length;
    }
  };

  void tokenize(const Low::Util::String &p_Input,
                Low::Util::List<Token> &p_TokenStream,
                Low::Util::List<Diagnostic> &p_Diagnostics);
} // namespace Lode