#include "LodeCheckerTestUtil.h"

#include "LodeChunk.h"
#include "LodeCompiler.h"
#include "LodeVm.h"
#include "LowUtilLogger.h"
#include "LowUtilName.h"

// The Name type and its 'text' literal through every stage.

// Low::Util::Name needs its buffer before the first name exists. It
// logs while setting up, so the logger has to come first.
class EngineNames : public testing::Environment
{
public:
  void SetUp() override
  {
    Low::Util::Log::initialize();
    Low::Util::Name::initialize();
  }

  void TearDown() override
  {
    Low::Util::Log::cleanup();
  }
};

static testing::Environment *const g_EngineNames =
    testing::AddGlobalTestEnvironment(new EngineNames());

static u32 name_index(const char *p_Text)
{
  return Low::Util::Name(p_Text).m_Index;
}

// ------------------------------------------------------------ lexer

TEST(NameLexer, Tokens)
{
  struct Row
  {
    const char *source;
    // without the end of file token
    Low::Util::List<Lode::TokenKind> kinds;
  };

  using TK = Lode::TokenKind;

  const Row l_Rows[] = {
      {"'Idle'", {TK::NameLiteral}},
      {"''", {TK::NameLiteral}},
      {"'Walk FWD + 1'", {TK::NameLiteral}},
      {"'a'+'b'", {TK::NameLiteral, TK::OpAdd, TK::NameLiteral}},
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

TEST(NameLexer, Unterminated)
{
  const char *l_Sources[] = {"'", "'abc", "'abc\n1"};

  for (const char *i_Source : l_Sources) {
    SCOPED_TRACE(i_Source);

    Low::Util::List<Lode::Token> l_Stream;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::tokenize(i_Source, l_Stream, l_Diagnostics);

    ASSERT_EQ(l_Diagnostics.size(), 1u);
    EXPECT_EQ(l_Diagnostics[0].code, DC::UnterminatedName);
  }
}

// The literal ends at the line break
TEST(NameLexer, NextLineIsStillLexed)
{
  Low::Util::List<Lode::Token> l_Stream;
  Low::Util::List<Lode::Diagnostic> l_Diagnostics;
  Lode::tokenize("'abc\n1", l_Stream, l_Diagnostics);

  ASSERT_EQ(l_Stream.size(), 3u);
  EXPECT_EQ(l_Stream[1].kind, Lode::TokenKind::IntLiteral);
}

// ------------------------------------------------------------ parser

TEST(NameParser, LiteralValues)
{
  struct Row
  {
    const char *source;
    const char *text;
  };

  const Row l_Rows[] = {
      {"'Idle'", "Idle"},
      {"'Walk_FWD'", "Walk_FWD"},
      {"''", ""},
      // unterminated ones must not lose a character or crash
      {"'ab", "ab"},
      {"'", ""},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    Checked l_Checked;
    check_snippet(l_Checked, i_Row.source);

    ASSERT_EQ(l_Checked.ast.get(l_Checked.ast.root).kind(),
              Lode::NodeKind::NameLiteralExpr);
    EXPECT_EQ(l_Checked.ast.get(l_Checked.ast.root)
                  .as<Lode::NameLiteralExpr>()
                  .index,
              name_index(i_Row.text));
  }
}

// ------------------------------------------------------------ checker

TEST(NameChecker, AcceptedAndRejected)
{
  const DiagnosticCase l_Cases[] = {
      {"func f() { val a: Name = 'x' }", {}},
      {"func f() { var a: Name\n a = 'x' }", {}},
      {"func f(a: Name): Name { return a }", {}},
      {"func f(a: Name): bool { return a == 'x' != false }", {}},

      {"func f() { val a: int = 'x' }", {{DC::TypeMismatch, 1}}},
      {"func f(): Name { return 1 }", {{DC::TypeMismatch, 1}}},
      {"func f() { if ('x') {} }", {{DC::TypeMismatch, 1}}},
      {"func f() { val a = 'x' == 1 }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f() { val a = 'x' < 'y' }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f() { val a = 'x' + 'y' }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f() { val a = int('x') }", {{DC::InvalidCast, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

// ------------------------------------------------------------ running it

struct NameCompiled
{
  Checked checked;
  Lode::Vm vm;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::CompileResult result;
  bool ok = false;
};

// Compares against a name made in C++
static void native_is_idle(Lode::NativeContext &p_Context)
{
  const Low::Util::Name l_Name(
      static_cast<u32>(p_Context.read_arg_slot(0)));
  p_Context.write_return_slot(
      0, l_Name == Low::Util::Name("Idle") ? 1u : 0u);
}

// Compiles the source and runs its parameterless "f"
static void run_name_f(NameCompiled &p_Compiled,
                       const char *p_Source, u64 &p_Result)
{
  p_Compiled.checked.environment.add_function(
      "is_idle", {Lode::g_TypeName}, Lode::g_TypeBool,
      &native_is_idle);

  check_file(p_Compiled.checked, p_Source);
  ASSERT_TRUE(p_Compiled.checked.ok);

  p_Compiled.ok = Lode::compile(
      p_Compiled.checked.environment, p_Compiled.checked.code,
      p_Compiled.checked.ast, p_Compiled.checked.result, p_Compiled.vm,
      p_Compiled.diagnostics, p_Compiled.result);
  ASSERT_TRUE(p_Compiled.ok);

  const Lode::NameId l_Name = p_Compiled.checked.names.insert("f");
  const Lode::FunctionId l_Id =
      p_Compiled.checked.result.symbols.find_function(l_Name, {});
  ASSERT_TRUE(l_Id.is_valid());

  Lode::Fiber l_Fiber;
  ASSERT_TRUE(p_Compiled.vm.push_frame(
      l_Fiber,
      p_Compiled.result.first_chunk +
          p_Compiled.checked.result.symbols.get_function(l_Id)
              .target_index));
  ASSERT_EQ(p_Compiled.vm.run(l_Fiber), Lode::RunResult::Ok);
  ASSERT_EQ(l_Fiber.stack_ptr, 1);

  p_Result = l_Fiber.stack[0];
}

TEST(NameRun, NameResults)
{
  struct Row
  {
    const char *source;
    const char *expected;
  };

  const Row l_Rows[] = {
      {"func f(): Name { return 'Idle' }", "Idle"},
      {"func f(): Name { var a: Name = 'a'\n a = 'b'\n return a }", "b"},
      {"func g(a: Name): Name { return a }\n"
       "func f(): Name { return g('Walk') }",
       "Walk"},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    NameCompiled l_Compiled;
    u64 l_Result = 0;
    run_name_f(l_Compiled, i_Row.source, l_Result);

    EXPECT_EQ(l_Result, name_index(i_Row.expected));
    EXPECT_STREQ(
        Low::Util::Name(static_cast<u32>(l_Result)).c_str(),
        i_Row.expected);
  }
}

TEST(NameRun, BoolResults)
{
  struct Row
  {
    const char *source;
    bool expected;
  };

  const Row l_Rows[] = {
      {"func f(): bool { return 'a' == 'a' }", true},
      {"func f(): bool { return 'a' == 'b' }", false},
      {"func f(): bool { return 'a' != 'b' }", true},
      // case matters
      {"func f(): bool { return 'idle' == 'Idle' }", false},
      // a Name without a value is the empty one
      {"func f(): bool { var a: Name\n return a == '' }", true},
      // the same name as in C++, so without the quotes
      {"func f(): bool { return is_idle('Idle') }", true},
      {"func f(): bool { return is_idle('Walk') }", false},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    NameCompiled l_Compiled;
    u64 l_Result = 0;
    run_name_f(l_Compiled, i_Row.source, l_Result);

    EXPECT_EQ(l_Result, i_Row.expected ? 1u : 0u);
  }
}
