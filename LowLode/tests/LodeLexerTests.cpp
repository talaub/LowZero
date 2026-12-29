#include <gtest/gtest.h>

#include "LodeDiagnostics.h"
#include "LodeLexer.h"

TEST(Lexer, EndOfFile)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("5392", stream, diagnostics);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[1].kind, Lode::TokenKind::EndOfFile);
  }
}

TEST(Lexer, Identifier)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("myIdent", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 7);
    EXPECT_TRUE(stream[0].first_on_line);
  }
}

TEST(Lexer, IdentifierAlphaNum)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("My2Ident50", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 10);
    EXPECT_TRUE(stream[0].first_on_line);
  }
}

TEST(Lexer, IdentifierUnderscore)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("_My_Ident", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 9);
    EXPECT_TRUE(stream[0].first_on_line);
  }
}

TEST(Lexer, FloatLiteral)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("5.32", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::FloatLiteral);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 4);
  }
}

TEST(Lexer, IntLiteral)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("5", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::IntLiteral);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 1);
  }
}

TEST(Lexer, IntLiteralDigits)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("5392", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::IntLiteral);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 0);
    EXPECT_EQ(stream[0].length, 4);
  }
}

TEST(Lexer, SkipWhiteSpace)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("  \t     myIdent  \n  12", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 3);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
    EXPECT_EQ(stream[0].col, 9);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 8);
    EXPECT_TRUE(stream[0].first_on_line);

    EXPECT_EQ(stream[1].kind, Lode::TokenKind::IntLiteral);
    EXPECT_TRUE(stream[1].first_on_line);
    EXPECT_EQ(stream[1].col, 3);
    EXPECT_EQ(stream[1].line, 2);
    EXPECT_EQ(stream[1].start, 20);
  }
}

TEST(Lexer, Keywords)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("if for while return val var func", stream,
                   diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 8);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::KwIf);
    EXPECT_EQ(stream[1].kind, Lode::TokenKind::KwFor);
    EXPECT_EQ(stream[2].kind, Lode::TokenKind::KwWhile);
    EXPECT_EQ(stream[3].kind, Lode::TokenKind::KwReturn);
    EXPECT_EQ(stream[4].kind, Lode::TokenKind::KwVal);
    EXPECT_EQ(stream[5].kind, Lode::TokenKind::KwVar);
    EXPECT_EQ(stream[6].kind, Lode::TokenKind::KwFunc);
  }
}

TEST(Lexer, BoolKeywords)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("true false truex falsey", stream, diagnostics);

  EXPECT_EQ(diagnostics.size(), 0);

  ASSERT_EQ(stream.size(), 5);
  EXPECT_EQ(stream[0].kind, Lode::TokenKind::KwTrue);
  EXPECT_EQ(stream[0].length, 4u);
  EXPECT_EQ(stream[1].kind, Lode::TokenKind::KwFalse);
  EXPECT_EQ(stream[1].length, 5u);
  // longer words that merely start with a keyword are names
  EXPECT_EQ(stream[2].kind, Lode::TokenKind::Identifier);
  EXPECT_EQ(stream[3].kind, Lode::TokenKind::Identifier);
  EXPECT_EQ(stream[4].kind, Lode::TokenKind::EndOfFile);
}

TEST(Lexer, LoopKeywords)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("break continue breaks continued", stream,
                 diagnostics);

  EXPECT_EQ(diagnostics.size(), 0);

  ASSERT_EQ(stream.size(), 5);
  EXPECT_EQ(stream[0].kind, Lode::TokenKind::KwBreak);
  EXPECT_EQ(stream[0].length, 5u);
  EXPECT_EQ(stream[1].kind, Lode::TokenKind::KwContinue);
  EXPECT_EQ(stream[1].length, 8u);
  EXPECT_EQ(stream[2].kind, Lode::TokenKind::Identifier);
  EXPECT_EQ(stream[3].kind, Lode::TokenKind::Identifier);
}

TEST(Lexer, LogicalOperators)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("&& || a&&b", stream, diagnostics);

  EXPECT_EQ(diagnostics.size(), 0);

  ASSERT_EQ(stream.size(), 6);
  EXPECT_EQ(stream[0].kind, Lode::TokenKind::OpAnd);
  EXPECT_EQ(stream[0].length, 2u);
  EXPECT_EQ(stream[1].kind, Lode::TokenKind::OpOr);
  EXPECT_EQ(stream[1].length, 2u);
  EXPECT_EQ(stream[3].kind, Lode::TokenKind::OpAnd);
}

TEST(Lexer, SingleAmpersandAndPipeAreNotOperators)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("a & b | c", stream, diagnostics);

  ASSERT_EQ(diagnostics.size(), 2);
  EXPECT_EQ(diagnostics[0].code,
            Lode::DiagnosticsCode::UnrecognizedToken);
  EXPECT_EQ(diagnostics[1].code,
            Lode::DiagnosticsCode::UnrecognizedToken);
  EXPECT_EQ(stream.size(), 4);
}

TEST(Lexer, ComparisonOperators)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("< <= > >= == != =", stream, diagnostics);

  EXPECT_EQ(diagnostics.size(), 0);

  ASSERT_EQ(stream.size(), 8);
  EXPECT_EQ(stream[0].kind, Lode::TokenKind::OpLess);
  EXPECT_EQ(stream[0].length, 1u);
  EXPECT_EQ(stream[1].kind, Lode::TokenKind::OpLessEqual);
  EXPECT_EQ(stream[1].length, 2u);
  EXPECT_EQ(stream[2].kind, Lode::TokenKind::OpGreater);
  EXPECT_EQ(stream[2].length, 1u);
  EXPECT_EQ(stream[3].kind, Lode::TokenKind::OpGreaterEqual);
  EXPECT_EQ(stream[3].length, 2u);
  EXPECT_EQ(stream[4].kind, Lode::TokenKind::OpEquals);
  EXPECT_EQ(stream[5].kind, Lode::TokenKind::OpNotEquals);
  EXPECT_EQ(stream[6].kind, Lode::TokenKind::OpAssign);
}

TEST(Lexer, ComparisonOperatorsWithoutSpaces)
{
  Low::Util::List<Lode::Token> stream;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::tokenize("a<=b>c", stream, diagnostics);

  EXPECT_EQ(diagnostics.size(), 0);

  ASSERT_EQ(stream.size(), 6);
  EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
  EXPECT_EQ(stream[1].kind, Lode::TokenKind::OpLessEqual);
  EXPECT_EQ(stream[2].kind, Lode::TokenKind::Identifier);
  EXPECT_EQ(stream[3].kind, Lode::TokenKind::OpGreater);
  EXPECT_EQ(stream[4].kind, Lode::TokenKind::Identifier);
}

TEST(Lexer, LineComments)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("// test\n    \t hello // test2    \n   \n ",
                   stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
  }
}

TEST(Lexer, BlockComments)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("test /* \n \n * hallo comment\n / * */ 2", stream,
                   diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 3);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
    EXPECT_EQ(stream[1].kind, Lode::TokenKind::IntLiteral);
  }
}

TEST(Lexer, NestedBlockComments)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("/* a /* b */ c */ x", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 0);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::Identifier);
  }
}

TEST(Lexer, UnterminatedBlockComment)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("/* /* */ x", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 1);

    EXPECT_EQ(stream.size(), 1);
    EXPECT_EQ(stream[0].kind, Lode::TokenKind::EndOfFile);
  }
}

TEST(Lexer, UnrecognizedChar)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("a @ b", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 1);
    EXPECT_EQ(diagnostics[0].code,
              Lode::DiagnosticsCode::UnrecognizedToken);
    EXPECT_EQ(diagnostics[0].line, 1);
    EXPECT_EQ(diagnostics[0].col, 3);
    EXPECT_EQ(diagnostics[0].length, 1);
    EXPECT_EQ(diagnostics[0].start, 2);

    EXPECT_EQ(stream.size(), 3);
  }
}

TEST(Lexer, UTF8)
{
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("ä x", stream, diagnostics);

    EXPECT_EQ(stream.size(), 2);
    EXPECT_EQ(stream[0].col, 3);
    EXPECT_EQ(stream[0].line, 1);
    EXPECT_EQ(stream[0].start, 3);

    EXPECT_EQ(diagnostics.size(), 1);
  }
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("// ä\nx", stream, diagnostics);
    EXPECT_EQ(stream[0].col, 1);
    EXPECT_EQ(stream[0].line, 2);

    EXPECT_EQ(stream.size(), 2);
  }
  {
    Low::Util::List<Lode::Token> stream;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::tokenize("😀", stream, diagnostics);

    EXPECT_EQ(diagnostics.size(), 1);
    EXPECT_EQ(diagnostics[0].length, 4);
  }
}
