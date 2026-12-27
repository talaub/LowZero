#include "LodeCheckerTestUtil.h"

// The type the checker gave the n-th statement of the n-th function
static Lode::TypeId statement_type(const Checked &p_Checked,
                                   const u32 p_Item, const u32 p_Stmt)
{
  return p_Checked.result
      .node_types[body_statement(p_Checked, p_Item, p_Stmt).index];
}

// The type the checker gave the body block of the n-th function
static Lode::TypeId body_type(const Checked &p_Checked, const u32 p_Item)
{
  const Lode::SourceFile &l_File =
      p_Checked.ast.get(p_Checked.ast.root).as<Lode::SourceFile>();
  const auto l_Items = p_Checked.ast.get_children(l_File.items);
  const Lode::FuncDecl &l_Decl =
      p_Checked.ast.get(l_Items[p_Item]).as<Lode::FuncDecl>();

  return p_Checked.result.node_types[l_Decl.body.index];
}

TEST(CheckerIf, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // conditions: bool and int are fine
      {"func f(a: bool) {\n  if (a) { }\n}", {}},
      {"func f(a: int) {\n  if (a) { }\n}", {}},
      {"func f(a: int, b: int) {\n  if (a < b) { }\n}", {}},
      {"func f(a: int) {\n  if (!a) { }\n}", {}},
      {"func f() {\n  if (1) { }\n}", {}},
      {"func f() {\n  if (true) { }\n}", {}},
      {"func g(): int { return 1 }\nfunc f() {\n  if (g()) { }\n}", {}},

      // a void condition is not one
      {"func g() {}\nfunc f() {\n  if (g()) { }\n}",
       {{DC::TypeMismatch, 3}}},
      // one mistake, one diagnostic, and the branches are still checked
      {"func f() {\n  if (x) { }\n}", {{DC::UnknownName, 2}}},
      {"func f() {\n  if (x) { y }\n}",
       {{DC::UnknownName, 2}, {DC::UnknownName, 2}}},
      {"func f(a: bool) {\n  if (a) { val x = y }\n}",
       {{DC::UnknownName, 2}}},
      {"func f(a: bool) {\n  if (a) { } else { y }\n}",
       {{DC::UnknownName, 2}}},

      // an if as a value
      {"func f(a: bool): int {\n  val x = if (a) { 1 } else { 2 }\n"
       "  return x\n}",
       {}},
      {"func f(a: bool): int {\n  val x: int = if (a) 1 else 2\n"
       "  return x\n}",
       {}},
      {"func f(a: bool): int {\n  return if (a) 1 else 2\n}", {}},
      {"func f(a: bool): bool {\n  return if (a) { true } else { false }\n}",
       {}},
      {"func f(a: bool) {\n  val x: bool = if (a) 1 else 2\n}",
       {{DC::TypeMismatch, 2}}},

      // the branches have to agree
      {"func f(a: bool) {\n  val x = if (a) { 1 } else { true }\n}",
       {{DC::TypeMismatch, 2}}},
      {"func f(a: bool) {\n  val x = if (a) { true } else { 1 }\n}",
       {{DC::TypeMismatch, 2}}},
      {"func f(a: bool): int {\n  return if (a) { true } else { false }\n}",
       {{DC::TypeMismatch, 2}}},
      // a branch with no value does not agree with one that has it
      {"func f(a: bool) {\n  val x = if (a) { } else { 1 }\n}",
       {{DC::TypeMismatch, 2}}},

      // without else it has no value
      {"func f(a: bool) {\n  val x = if (a) { 1 }\n}", {{DC::VoidValue, 2}}},
      {"func f(a: bool) {\n  if (a) { 1 }\n}", {}},

      // a branch that never finishes fits any type
      {"func f(a: bool): int {\n  val x = if (a) { 1 } else { return 0 }\n"
       "  return x\n}",
       {}},
      {"func f(a: bool): int {\n  val x = if (a) { return 0 } else { 1 }\n"
       "  return x\n}",
       {}},
      {"func f(a: bool): int {\n  val x = if (a) { return 0 } else { true }\n"
       "  return 1\n}",
       {}},

      // blocks are scopes
      {"func f(a: bool) {\n  if (a) { val x = 1 }\n  val y = x\n}",
       {{DC::UnknownName, 3}}},
      {"func f(a: bool) {\n  if (a) { val x = 1 } else { val x = 2 }\n}",
       {}},
      {"func f(a: bool) {\n  val x = 1\n  if (a) { val x = 2 }\n}", {}},
      {"func f(a: bool) {\n  val x = 1\n  if (a) { val x = 2\n val x = 3 }\n}",
       {{DC::DuplicateName, 4}}},
      {"func f(a: bool): int {\n  val x = 1\n  if (a) { return x }\n"
       "  return 0\n}",
       {}},

      // MissingReturn follows the type of the body
      {"func f(a: bool): int {\n  if (a) { return 1 } else { return 2 }\n}",
       {}},
      {"func f(a: bool): int {\n  if (a) return 1 else return 2\n}", {}},
      {"func f(a: bool): int {\n  if (a) { return 1 }\n  return 2\n}", {}},
      {"func f(a: int): int {\n  if (a < 0) { return 0 }\n"
       "  else if (a < 10) { return 1 }\n  else { return 2 }\n}",
       {}},
      {"func f(a: bool): int {\n  if (a) { return 1 } else { return 2 }\n"
       "  return 3\n}",
       {}},
      {"func f(): int {\n  return 1\n  f()\n}", {}},
      {"func f(a: bool): int {\n  if (a) { return 1 }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: int): int {\n  if (a < 0) { return 0 }\n"
       "  else if (a < 10) { return 1 }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: bool): int {\n  if (a) { return 1 } else { 2 }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: bool): int {\n  if (a) { } else { return 2 }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: bool): int {\n  if (a) { return 1 }\n  f(a)\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(): int {\n  val x = 1\n}", {{DC::MissingReturn, 1}}},
      {"func f(): int {}", {{DC::MissingReturn, 1}}},
      {"func f(): int {\n  5\n}", {{DC::MissingReturn, 1}}},
      // void functions never need a return
      {"func f(a: bool) {\n  if (a) { return }\n}", {}},
      {"func f(a: bool) {\n  if (a) { } else { }\n}", {}},

      // return types are still checked inside branches
      {"func f(a: bool): int {\n  if (a) return true else return 1\n}",
       {{DC::TypeMismatch, 2}}},
      {"func f(a: bool): int {\n  if (a) { return true } else { return 1 }\n}",
       {{DC::TypeMismatch, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerIf, ResultTypes)
{
  struct Row
  {
    const char *statement;
    Lode::TypeId type;
  };

  const Row l_Rows[] = {
      {"if (a) { 1 } else { 2 }", Lode::g_TypeInt},
      {"if (a) 1 else 2", Lode::g_TypeInt},
      {"if (a) { true } else { false }", Lode::g_TypeBool},
      {"if (1) { 1 } else { 2 }", Lode::g_TypeInt},
      {"if (a) 1 else if (a) 2 else 3", Lode::g_TypeInt},

      // no else, or nothing to give: void
      {"if (a) { 1 }", Lode::g_TypeVoid},
      {"if (a) { }", Lode::g_TypeVoid},
      {"if (a) { } else { }", Lode::g_TypeVoid},
      {"if (a) { return 1 }", Lode::g_TypeVoid},
      {"if (a) { val x = 1 } else { val y = 2 }", Lode::g_TypeVoid},
      {"if (a) { return 1 } else if (a) { return 2 }", Lode::g_TypeVoid},

      // Never fits any type
      {"if (a) { return 1 } else { return 2 }", Lode::g_TypeNever},
      {"if (a) { return 1 } else if (a) { return 2 } else { return 3 }",
       Lode::g_TypeNever},
      {"if (a) { return 1 } else { 2 }", Lode::g_TypeInt},
      {"if (a) { 1 } else { return 2 }", Lode::g_TypeInt},

      // a mistake gives Error, so nothing else is reported about it
      {"if (a) { 1 } else { true }", Lode::g_TypeError},
      {"if (undefined) { 1 } else { 2 }", Lode::g_TypeInt},
      {"if (a) { undefined } else { 2 }", Lode::g_TypeError},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.statement);

    Checked l_Checked;
    check_file(l_Checked,
               Low::Util::String("func f(a: bool): int {\n  ") +
                   i_Row.statement + "\n  return 0\n}");

    EXPECT_EQ(statement_type(l_Checked, 0, 0), i_Row.type);
  }
}

TEST(CheckerIf, BlockTypes)
{
  struct Row
  {
    const char *statements;
    Lode::TypeId type;
  };

  const Row l_Rows[] = {
      // the last statement gives the type
      {"1", Lode::g_TypeInt},
      {"true", Lode::g_TypeBool},
      {"val x = 1\n  x", Lode::g_TypeInt},
      {"f(true)", Lode::g_TypeInt},

      // nothing to give: void
      {"", Lode::g_TypeVoid},
      {"val x = 1", Lode::g_TypeVoid},
      {"1\n  val x = 2", Lode::g_TypeVoid},

      // a statement that never finishes makes the whole block Never,
      // wherever it is
      {"return 1", Lode::g_TypeNever},
      {"val x = 1\n  return x", Lode::g_TypeNever},
      {"return 1\n  f(true)", Lode::g_TypeNever},
      {"return 1\n  val x = 2", Lode::g_TypeNever},
      {"if (a) { return 1 } else { return 2 }", Lode::g_TypeNever},
      {"if (a) { return 1 } else { return 2 }\n  3", Lode::g_TypeNever},
      {"if (a) { return 1 }\n  3", Lode::g_TypeInt},
      {"if (a) { return 1 }", Lode::g_TypeVoid},

      // a mistake in the last statement
      {"unknown", Lode::g_TypeError},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.statements);

    Checked l_Checked;
    check_file(l_Checked, Low::Util::String("func f(a: bool): int {\n  ") +
                              i_Row.statements + "\n}");

    EXPECT_EQ(body_type(l_Checked, 0), i_Row.type);
  }
}

TEST(CheckerIf, TheBlocksOfAnIfHaveTheirOwnTypes)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool): int {\n"
                        "  if (a) { 1 } else { return 2 }\n"
                        "  return 0\n"
                        "}");

  const Lode::IfExpr l_If =
      l_Checked.ast.get(body_statement(l_Checked, 0, 0))
          .as<Lode::IfExpr>();

  EXPECT_EQ(l_Checked.result.node_types[l_If.condition.index],
            Lode::g_TypeBool);
  EXPECT_EQ(l_Checked.result.node_types[l_If.block.index],
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_If.else_block.index],
            Lode::g_TypeNever);
}

TEST(CheckerIf, InitializerGetsTheTypeOfTheIf)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool): int {\n"
                        "  val x = if (a) { 1 } else { 2 }\n"
                        "  val y = if (a) { true } else { false }\n"
                        "  return x\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 1)).type,
            Lode::g_TypeBool);
}

TEST(CheckerIf, BranchesSeeTheLocalsOfTheirFunction)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: int): int {\n"
                        "  val x = a + 1\n"
                        "  if (x > 2) { return x } else { return a }\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_EQ(statement_type(l_Checked, 0, 1), Lode::g_TypeNever);
}
