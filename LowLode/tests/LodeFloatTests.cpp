#include "LodeCheckerTestUtil.h"

#include "LodeChunk.h"
#include "LodeCompiler.h"
#include "LodeVm.h"

// Float code through every stage, and the automatic int to float conversion.
// Also covers overload resolution with that conversion.

// ------------------------------------------------------------ lexer

TEST(FloatLexer, WhereADotBelongsToTheNumber)
{
  struct Row
  {
    const char *source;
    // without the end of file token
    Low::Util::List<Lode::TokenKind> kinds;
  };

  using TK = Lode::TokenKind;

  const Row l_Rows[] = {
      {"5.0", {TK::FloatLiteral}},
      {".5", {TK::FloatLiteral}},
      {"5.", {TK::IntLiteral, TK::Dot}},
      {"5.x", {TK::IntLiteral, TK::Dot, TK::Identifier}},
      {"a.b", {TK::Identifier, TK::Dot, TK::Identifier}},
      {"1.5+.5", {TK::FloatLiteral, TK::OpAdd, TK::FloatLiteral}},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    Low::Util::List<Lode::Token> l_Stream;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::tokenize(i_Row.source, l_Stream, l_Diagnostics);

    EXPECT_TRUE(l_Diagnostics.empty());
    ASSERT_EQ(l_Stream.size(), i_Row.kinds.size() + 1);
    for (u32 i = 0; i < i_Row.kinds.size(); ++i) {
      EXPECT_EQ(l_Stream[i].kind, i_Row.kinds[i]) << "token " << i;
    }
  }
}

// ------------------------------------------------------------ parser

TEST(FloatParser, LiteralValues)
{
  struct Row
  {
    const char *source;
    float value;
  };

  const Row l_Rows[] = {
      {"5.0", 5.0f},
      {"0.25", 0.25f},
      {".5", 0.5f},
      {"123.75", 123.75f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    Checked l_Checked;
    check_snippet(l_Checked, i_Row.source);

    EXPECT_TRUE(l_Checked.parse_diagnostics.empty());
    ASSERT_EQ(l_Checked.ast.get(l_Checked.ast.root).kind(),
              Lode::NodeKind::FloatLiteralExpr);
    EXPECT_EQ(l_Checked.ast.get(l_Checked.ast.root)
                  .as<Lode::FloatLiteralExpr>()
                  .value,
              i_Row.value);
  }
}

TEST(FloatParser, LiteralOutOfRange)
{
  // 4e39 does not fit into an f32
  Checked l_Checked;
  check_snippet(l_Checked,
                "4000000000000000000000000000000000000000.0");

  ASSERT_EQ(l_Checked.parse_diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.parse_diagnostics[0].code, DC::FloatOutOfRange);
}

// ------------------------------------------------------------ checker

TEST(FloatChecker, AcceptedAndRejected)
{
  const DiagnosticCase l_Cases[] = {
      {"func f(a: float): float { return a * 2.0 - 1.0 / a }", {}},
      {"func f(a: float): float { return -a }", {}},
      {"func f(a: float, b: float): bool { return a < b == a >= b }",
       {}},
      {"func f(a: float, b: float): bool { return a != b }", {}},
      {"func f() { var x: float\n x = 1.5\n x += 2.0\n x++\n --x }",
       {}},

      {"func f(): int { return 1.5 }", {{DC::TypeMismatch, 1}}},
      {"func f() { var x = 1.5\n x = true }",
       {{DC::TypeMismatch, 2}}},
      // floats are not conditions
      {"func f() { if (1.5) {} }", {{DC::TypeMismatch, 1}}},
      {"func f() { while (1.5) {} }", {{DC::TypeMismatch, 1}}},
      {"func f() { val a = !1.5 }", {{DC::OperatorNotDefined, 1}}},
      {"func f() { val a = 1.5 && true }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f() { val a = 1.5 + true }",
       {{DC::OperatorNotDefined, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

// ------------------------------------------------------------ compiler

struct FloatCompiled
{
  Checked checked;
  Lode::Vm vm;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::CompileResult result;
  bool ok = false;
};

static void compile_float_file(FloatCompiled &p_Compiled,
                               const Low::Util::String &p_Code)
{
  check_file(p_Compiled.checked, p_Code);
  EXPECT_TRUE(p_Compiled.checked.ok);

  p_Compiled.ok = Lode::compile(
      p_Compiled.checked.environment, p_Compiled.checked.code,
      p_Compiled.checked.ast, p_Compiled.checked.result, p_Compiled.vm,
      p_Compiled.diagnostics,
      p_Compiled.result);
}

TEST(FloatCompiler, Disassembly)
{
  struct Row
  {
    const char *source;
    // constants are printed as their raw bits
    const char *expected;
  };

  const Row l_Rows[] = {
      {"func f(): float { return 1.5 + 2.0 }",
       "00000  PushConst 0  ; 1069547520\n"
       "00003  PushConst 1  ; 1073741824\n"
       "00006  AddFloat\n"
       "00007  Return\n"
       "00008  Return\n"},
      // ++ adds 1.0 and not the integer 1
      {"func f() { var x = 1.5\n x++ }",
       "00000  PushConst 0  ; 1069547520\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  PushConst 1  ; 1065353216\n"
       "00012  AddFloat\n"
       "00013  StoreLocal 0\n"
       "00016  Return\n"},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);
    ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);

    Low::Util::StringBuilder l_Out;
    Lode::disassemble(l_Compiled.vm.chunks[0], l_Out);
    EXPECT_STREQ(l_Out.get().c_str(), i_Row.expected);
  }
}

// ------------------------------------------------------------ running it

// Runs "f", which takes no parameters
static Lode::RunResult run_f(FloatCompiled &p_Compiled,
                             Lode::Fiber &p_Fiber)
{
  const Lode::NameId l_Name = p_Compiled.checked.names.insert("f");
  const Lode::FunctionId l_Id =
      p_Compiled.checked.result.symbols.find_function(l_Name, {});
  EXPECT_TRUE(l_Id.is_valid());

  EXPECT_TRUE(p_Compiled.vm.push_frame(
      p_Fiber,
      p_Compiled.result.first_chunk +
          p_Compiled.checked.result.symbols.get_function(l_Id)
              .target_index));

  return p_Compiled.vm.run(p_Fiber);
}

TEST(FloatRun, FloatResults)
{
  struct Row
  {
    const char *source;
    float expected;
  };

  const Row l_Rows[] = {
      {"func f(): float { return 1.5 + 2.25 }", 3.75f},
      {"func f(): float { return 1.5 - 4.0 }", -2.5f},
      {"func f(): float { return 1.5 * 4.0 }", 6.0f},
      {"func f(): float { return 7.0 / 2.0 }", 3.5f},
      {"func f(): float { return -(2.5) + 1.0 }", -1.5f},
      {"func f(): float { var x: float\n return x }", 0.0f},

      {"func f(): float { var x = 10.0\n x += 2.0\n x -= 4.0\n"
       " x *= 3.0\n x /= 2.0\n return x }",
       12.0f},
      {"func f(): float { var x = 1.5\n val y = x++\n"
       " return y * 10.0 + x }",
       17.5f},
      {"func f(): float { var x = 1.5\n val y = ++x\n"
       " return y * 10.0 + x }",
       27.5f},
      {"func f(): float { var x = 1.5\n x--\n --x\n return x }", -0.5f},

      {"func g(a: float, b: float): float { return a - b }\n"
       "func f(): float { return g(5.5, 2.0) }",
       3.5f},
      {"func f(): float { return if (1.0 < 2.0) 1.5 else 2.5 }", 1.5f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(FloatRun, Comparisons)
{
  struct Row
  {
    const char *expression;
    bool expected;
  };

  // 3e38 * 10.0 is infinity, and infinity minus itself is NaN
#define LODE_NAN                                                       \
  "(300000000000000000000000000000000000000.0 * 10.0 - "               \
  "300000000000000000000000000000000000000.0 * 10.0)"

  const Row l_Rows[] = {
      {"1.0 < 2.0", true},
      {"2.0 < 2.0", false},
      {"2.0 <= 2.0", true},
      {"3.0 > 2.0", true},
      {"2.0 >= 2.5", false},
      {"2.5 == 2.5", true},
      {"2.5 != 2.5", false},
      // negative values compare by value and not by their bits
      {"-2.0 < -1.0", true},
      {"-0.0 == 0.0", true},
      {"-0.0 != 0.0", false},
      {LODE_NAN " == " LODE_NAN, false},
      {LODE_NAN " != " LODE_NAN, true},
  };

#undef LODE_NAN

  for (const Row &i_Row : l_Rows) {
    const Low::Util::String l_Source =
        func_returning("", "bool", i_Row.expression);
    SCOPED_TRACE(l_Source.c_str());

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, l_Source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(l_Fiber.stack[0], i_Row.expected ? 1u : 0u);
  }
}

TEST(FloatRun, DivisionByZeroStopsTheFiber)
{
  const char *l_Sources[] = {
      "func f(): float { return 1.0 / 0.0 }",
      "func f(): float { return 1.0 / -0.0 }",
  };

  for (const char *i_Source : l_Sources) {
    SCOPED_TRACE(i_Source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Error);
    EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::DivideByZero);
  }
}

// ------------------------------------------------------------ int to float

TEST(IntToFloat, Checker)
{
  const DiagnosticCase l_Cases[] = {
      {"func f() { val x: float = 1 }", {}},
      {"func f() { var x = 1.5\n x = 2 }", {}},
      {"func f(): float { return 1 }", {}},
      {"func f(a: int): float { return a + 1.5 }", {}},
      {"func f(a: int): bool { return 1.5 < a }", {}},
      {"func f() { var x = 1.5\n x += 2 }", {}},
      {"func f(c: bool): float { return if (c) 1 else 2.5 }", {}},
      {"func f(c: bool): float { return if (c) 2.5 else { 1 } }", {}},

      // float to int is never automatic
      {"func f() { val x: int = 2.5 }", {{DC::TypeMismatch, 1}}},
      {"func f(): int { return 2.5 }", {{DC::TypeMismatch, 1}}},
      {"func f() { var i = 1\n i = 1.5 }", {{DC::TypeMismatch, 2}}},
      {"func f() { var i = 1\n i += 1.5 }",
       {{DC::OperatorNotDefined, 2}}},
      {"func f(c: bool) { val x = if (c) 1 else true }",
       {{DC::TypeMismatch, 1}}},
      // a void initializer is reported once
      {"func g() {}\nfunc f() { val x: float = g() }",
       {{DC::VoidValue, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(IntToFloat, ConvertsRightAfterTheIntSideIsPushed)
{
  FloatCompiled l_Compiled;
  compile_float_file(l_Compiled, "func f(): float { return 1 + 2.5 }");
  ASSERT_TRUE(l_Compiled.ok);
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);

  Low::Util::StringBuilder l_Out;
  Lode::disassemble(l_Compiled.vm.chunks[0], l_Out);
  EXPECT_STREQ(l_Out.get().c_str(), "00000  PushConst 0  ; 1\n"
                                    "00003  IntToFloat\n"
                                    "00004  PushConst 1  ; 1075838976\n"
                                    "00007  AddFloat\n"
                                    "00008  Return\n"
                                    "00009  Return\n");
}

TEST(IntToFloat, Results)
{
  struct Row
  {
    const char *source;
    float expected;
  };

  const Row l_Rows[] = {
      {"func f(): float { val x: float = 1\n return x }", 1.0f},
      {"func f(): float { val x: float = -3\n return x }", -3.0f},
      {"func f(): float { val x: float = 1 + 2\n return x }", 3.0f},
      {"func f(): float { var x = 1.5\n x = 3\n return x }", 3.0f},
      {"func f(): float { var x: float\n return x = 2 }", 2.0f},
      {"func f(): float { return 7 }", 7.0f},

      {"func f(): float { return 1 + 2.5 }", 3.5f},
      {"func f(): float { return 2.5 - 1 }", 1.5f},
      {"func f(): float { return 3 * 1.5 }", 4.5f},
      {"func f(): float { return 7 / 2.0 }", 3.5f},
      {"func f(): float { return -3 + 0.5 }", -2.5f},

      {"func f(): float { var x = 1.5\n x += 2\n x -= 1\n x *= 4\n"
       " x /= 2\n return x }",
       5.0f},
      {"func f(): float { var x = 1.5\n val y = (x += 2)\n return y }",
       3.5f},

      {"func f(): float { return if (true) 1 else 2.5 }", 1.0f},
      {"func f(): float { return if (false) 1 else 2.5 }", 2.5f},
      {"func f(): float { return if (false) 2.5 else 1 }", 1.0f},
      {"func f(): float { return if (true) { 1 } else { 2.5 } }", 1.0f},
      {"func f(): float { return if (false) 1 else if (true) 2 else 3.5 }",
       2.0f},
      {"func f(): float { val x: float = if (true) 4 else 5\n return x }",
       4.0f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(IntToFloat, MixedComparisons)
{
  const char *l_True[] = {"2 < 2.5", "3 == 3.0", "2.5 != 2", "-1 < 0.5"};

  for (const char *i_Expression : l_True) {
    const Low::Util::String l_Source =
        func_returning("", "bool", i_Expression);
    SCOPED_TRACE(l_Source.c_str());

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, l_Source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(l_Fiber.stack[0], 1u);
  }
}

// ------------------------------------------------------- call arguments

TEST(IntToFloatCall, Checker)
{
  const DiagnosticCase l_Cases[] = {
      {"func g(a: float) {}\nfunc f() { g(1) }", {}},
      {"func g(a: float, b: int) {}\nfunc f() { g(1, 2) }", {}},
      // an exact match settles what would otherwise be ambiguous
      {"func g(a: float, b: int) {}\nfunc g(a: int, b: float) {}\n"
       "func g(a: int, b: int) {}\nfunc f() { g(1, 1) }",
       {}},

      {"func g(a: int) {}\nfunc f() { g(1.5) }",
       {{DC::NoMatchingFunction, 2}}},
      {"func g(a: float, b: int) {}\nfunc g(a: int, b: float) {}\n"
       "func f() { g(1, 1) }",
       {{DC::AmbiguousCall, 3}}},
      // fewer conversions do not win
      {"func g(a: float, b: float) {}\nfunc g(a: int, b: float) {}\n"
       "func f() { g(1, 1) }",
       {{DC::AmbiguousCall, 3}}},
      // the bad argument is the only error
      {"func g(a: float, b: float) {}\nfunc g(a: int, b: float) {}\n"
       "func f() { g(missing, 1) }",
       {{DC::UnknownName, 3}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(IntToFloatCall, Results)
{
  struct Row
  {
    const char *source;
    float expected;
  };

  const Row l_Rows[] = {
      {"func g(a: float): float { return a + 0.5 }\n"
       "func f(): float { return g(2) }",
       2.5f},
      // only the int argument is converted
      {"func g(a: float, b: float): float { return a - b }\n"
       "func f(): float { return g(5, 1.5) }",
       3.5f},
      // the exact match wins, declared after or before the other one
      {"func g(a: float): float { return 1.0 }\n"
       "func g(a: int): float { return 2.0 }\n"
       "func f(): float { return g(7) }",
       2.0f},
      {"func g(a: int): float { return 2.0 }\n"
       "func g(a: float): float { return 1.0 }\n"
       "func f(): float { return g(7) }",
       2.0f},
      {"func g(a: int): float { return 2.0 }\n"
       "func g(a: float): float { return 1.0 }\n"
       "func f(): float { return g(7.0) }",
       1.0f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}

// ------------------------------------------------------------ casts

TEST(Cast, Checker)
{
  const DiagnosticCase l_Cases[] = {
      {"func f() { val a: float = float(1)\n val b: int = int(2.5) }", {}},
      // casting to the type it already has is allowed
      {"func f() { val a: int = int(3)\n val b: float = float(2.5) }", {}},
      {"func f(): float { return float(int(2.5)) }", {}},
      // the int result still converts on its own
      {"func f(): float { return int(2.5) }", {}},

      {"func f(): int { return float(1) }", {{DC::TypeMismatch, 1}}},
      {"func f() { val a = int(true) }", {{DC::InvalidCast, 1}}},
      {"func f() { val a = float(false) }", {{DC::InvalidCast, 1}}},
      {"func f() { val a = bool(1) }", {{DC::InvalidCast, 1}}},
      {"func g() {}\nfunc f() { val a = int(g()) }",
       {{DC::InvalidCast, 2}}},
      {"func f() { val a = int() }", {{DC::NoMatchingFunction, 1}}},
      {"func f() { val a = int(1, 2) }", {{DC::NoMatchingFunction, 1}}},
      // the bad argument is the only error
      {"func f() { val a = int(missing) }", {{DC::UnknownName, 1}}},

      // type names are ordinary names, so a declaration wins over the cast
      {"func int(a: bool): int { return 7 }\n"
       "func f(): int { return int(true) }",
       {}},
      {"func f() { val float = 1\n val a = float(2) }",
       {{DC::NotCallable, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(Cast, Disassembly)
{
  struct Row
  {
    const char *source;
    const char *expected;
  };

  const Row l_Rows[] = {
      {"func f(): int { return int(2.5) }",
       "00000  PushConst 0  ; 1075838976\n"
       "00003  FloatToInt\n"
       "00004  Return\n"
       "00005  Return\n"},
      // same type, so there is nothing to do
      {"func f(): int { return int(3) }",
       "00000  PushConst 0  ; 3\n"
       "00003  Return\n"
       "00004  Return\n"},
      // the cast first, then the automatic conversion back
      {"func f(): float { return int(2.5) }",
       "00000  PushConst 0  ; 1075838976\n"
       "00003  FloatToInt\n"
       "00004  IntToFloat\n"
       "00005  Return\n"
       "00006  Return\n"},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);
    ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);

    Low::Util::StringBuilder l_Out;
    Lode::disassemble(l_Compiled.vm.chunks[0], l_Out);
    EXPECT_STREQ(l_Out.get().c_str(), i_Row.expected);
  }
}

TEST(Cast, IntResults)
{
  struct Row
  {
    const char *source;
    i32 expected;
  };

  const Row l_Rows[] = {
      // cuts towards zero
      {"func f(): int { return int(2.999) }", 2},
      {"func f(): int { return int(-2.5) }", -2},
      {"func f(): int { return int(-0.5) }", 0},
      {"func f(): int { return int(7) }", 7},
      {"func f(): int { return int(7 / 2.0) }", 3},
      // the ends of the int range
      {"func f(): int { return int(2147483520.0) }", 2147483520},
      {"func f(): int { return int(-2147483648.0) }", -2147483647 - 1},

      {"func f(): int { val a = 10\n return a + int(2.5) }", 12},
      {"func g(a: int, b: int): int { return a - b }\n"
       "func f(): int { return g(10, int(2.5)) }",
       8},
      // the cast decides which overload is called
      {"func g(a: int): int { return 1 }\n"
       "func g(a: float): int { return 2 }\n"
       "func f(): int { return g(int(7.5)) }",
       1},
      {"func int(a: bool): int { return 7 }\n"
       "func f(): int { return int(true) }",
       7},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(static_cast<i32>(static_cast<u32>(l_Fiber.stack[0])),
              i_Row.expected);
  }
}

TEST(Cast, FloatResults)
{
  struct Row
  {
    const char *source;
    float expected;
  };

  const Row l_Rows[] = {
      {"func f(): float { return float(-3) }", -3.0f},
      {"func f(): float { return float(2.5) }", 2.5f},
      {"func f(): float { return float(7) / 2 }", 3.5f},
      {"func f(): float { return float(int(2.75)) + 0.5 }", 2.5f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(Cast, ValueThatDoesNotFitStopsTheFiber)
{
  // 3e38 * 10.0 is infinity, and infinity minus itself is NaN
#define LODE_INF "300000000000000000000000000000000000000.0 * 10.0"

  const char *l_Sources[] = {
      "func f(): int { return int(2147483648.0) }",
      // the next float below the smallest int
      "func f(): int { return int(-2147483904.0) }",
      "func f(): int { return int(" LODE_INF ") }",
      "func f(): int { return int(" LODE_INF " - " LODE_INF ") }",
  };

#undef LODE_INF

  for (const char *i_Source : l_Sources) {
    SCOPED_TRACE(i_Source);

    FloatCompiled l_Compiled;
    compile_float_file(l_Compiled, i_Source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_f(l_Compiled, l_Fiber), Lode::RunResult::Error);
    EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::InvalidCast);
  }
}
