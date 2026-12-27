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

TEST(CheckerWhile, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // conditions: bool and int are fine
      {"func f(a: bool) {\n  while (a) { }\n}", {}},
      {"func f(a: int) {\n  while (a) { }\n}", {}},
      {"func f(a: int, b: int) {\n  while (a < b) { }\n}", {}},
      {"func f(a: int) {\n  while (!a) { }\n}", {}},
      {"func f() {\n  while (1) { }\n}", {}},
      {"func f() {\n  while (true) { }\n}", {}},
      {"func g(): int { return 1 }\nfunc f() {\n  while (g()) { }\n}", {}},
      {"func f(a: bool) {\n  while (a) 1\n}", {}},

      // a void condition is not one
      {"func g() {}\nfunc f() {\n  while (g()) { }\n}",
       {{DC::TypeMismatch, 3}}},
      // one mistake, one diagnostic, and the body is still checked
      {"func f() {\n  while (x) { }\n}", {{DC::UnknownName, 2}}},
      {"func f() {\n  while (x) { y }\n}",
       {{DC::UnknownName, 2}, {DC::UnknownName, 2}}},
      {"func f(a: bool) {\n  while (a) { val x = y }\n}",
       {{DC::UnknownName, 2}}},
      {"func f(a: bool) {\n  while (a) y\n}", {{DC::UnknownName, 2}}},

      // the value of the body is thrown away
      {"func f(a: bool) {\n  while (a) { 1 }\n}", {}},
      {"func f(a: bool) {\n  while (a) { 1\n true }\n}", {}},

      // blocks are scopes
      {"func f(a: bool) {\n  while (a) { val x = 1 }\n  val y = x\n}",
       {{DC::UnknownName, 3}}},
      {"func f(a: bool) {\n  while (a) { val x = 1 }\n"
       "  while (a) { val x = 2 }\n}",
       {}},
      {"func f(a: bool) {\n  while (a) { val x = 1 }\n  val x = 2\n}", {}},
      {"func f(a: bool) {\n  val x = 1\n  while (a) { val x = 2 }\n}", {}},
      {"func f(a: bool) {\n  while (a) { val x = 1\n val x = 2 }\n}",
       {{DC::DuplicateName, 3}}},
      // the body sees the locals and parameters around it
      {"func f(a: int): int {\n  val x = 1\n  while (a < x) { val y = x + a }\n"
       "  return x\n}",
       {}},
      {"func f(a: int) {\n  var i = 0\n  while (i < a) { i }\n}", {}},
      // the condition does not see what the body declares
      {"func f(a: bool) {\n  while (x) { val x = a }\n}",
       {{DC::UnknownName, 2}}},

      // nesting
      {"func f(a: bool) {\n  while (a) { while (a) { } }\n}", {}},
      {"func f(a: bool) {\n  while (a) while (a) { }\n}", {}},
      {"func f(a: bool) {\n  if (a) { while (a) { } } else { while (a) { } }\n}",
       {}},
      {"func f(a: bool) {\n  if (a) while (a) { }\n}", {}},
      {"func f(a: bool) {\n  while (a) { if (a) { } else { } }\n}", {}},
      {"func f(a: bool) {\n  while (a) { while (a) { val x = 1 }\n"
       "  val y = x }\n}",
       {{DC::UnknownName, 3}}},
      // mistakes inside the body of a loop are found
      {"func f(a: bool) {\n  while (a) { if (a) { 1 } else { true } }\n}",
       {{DC::TypeMismatch, 2}}},

      // MissingReturn: a loop might not run, so it never counts as a return
      {"func f(a: bool): int {\n  while (a) { return 1 }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: bool): int {\n  while (a) { }\n}",
       {{DC::MissingReturn, 1}}},
      {"func f(a: bool): int {\n  while (a) { return 1 }\n  return 2\n}",
       {}},
      {"func f(a: bool): int {\n  return 1\n  while (a) { }\n}", {}},
      {"func f(a: bool): int {\n"
       "  while (a) { if (a) { return 1 } else { return 2 } }\n"
       "  return 0\n}",
       {}},
      {"func f(a: bool) {\n  while (a) { return }\n}", {}},

      // return types are still checked inside loops
      {"func f(a: bool): int {\n  while (a) { return true }\n  return 0\n}",
       {{DC::TypeMismatch, 2}}},
      {"func f(a: bool): int {\n  while (a) return true\n  return 0\n}",
       {{DC::TypeMismatch, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerWhile, BreakAndContinue)
{
  const DiagnosticCase l_Cases[] = {
      // inside a loop
      {"func f(a: bool) {\n  while (a) { break }\n}", {}},
      {"func f(a: bool) {\n  while (a) { continue }\n}", {}},
      {"func f(a: bool) {\n  while (a) break\n}", {}},
      {"func f(a: bool) {\n  while (a) { if (a) break else continue }\n}", {}},
      {"func f(a: bool) {\n  while (a) { while (a) { continue }\n break }\n}",
       {}},
      // after an inner loop we are still in the outer one
      {"func f(a: bool) {\n  while (a) { while (a) { }\n break }\n}", {}},
      // in the branch of an if that is a value
      {"func f(a: bool) {\n  while (a) {\n"
       "    val x = 5 + if (a) { break } else { 1 }\n  }\n}",
       {}},

      // outside a loop
      {"func f() {\n  break\n}", {{DC::OutsideLoop, 2}}},
      {"func f() {\n  continue\n}", {{DC::OutsideLoop, 2}}},
      {"func f(a: bool) {\n  if (a) { break }\n}", {{DC::OutsideLoop, 2}}},
      {"func f(a: bool) {\n  while (a) { }\n  continue\n}",
       {{DC::OutsideLoop, 3}}},
      {"func f() {\n  break\n  continue\n}",
       {{DC::OutsideLoop, 2}, {DC::OutsideLoop, 3}}},
      // Never, so no missing return on top of it
      {"func f(): int {\n  break\n}", {{DC::OutsideLoop, 2}}},

      // leaving a loop is not a return
      {"func f(a: bool): int {\n  while (a) { break }\n}",
       {{DC::MissingReturn, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerWhile, BreakAndContinueAreNever)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool) {\n"
                        "  while (a) { break }\n"
                        "  while (a) { continue }\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);

  for (u32 i = 0; i < 2; ++i) {
    SCOPED_TRACE(i);

    const Lode::WhileStmt l_While =
        l_Checked.ast.get(body_statement(l_Checked, 0, i))
            .as<Lode::WhileStmt>();
    EXPECT_EQ(l_Checked.result.node_types[l_While.block.index],
              Lode::g_TypeNever);
  }
}

TEST(CheckerWhile, AWhileHasNoValue)
{
  const char *l_Statements[] = {
      "while (a) { }",
      "while (a) { 1 }",
      "while (a) 1",
      "while (a) { return 1 }",
      "while (a) { while (a) { } }",
      "while (undefined) { }",
      "while (a) { undefined }",
  };

  for (const char *i_Statement : l_Statements) {
    SCOPED_TRACE(i_Statement);

    Checked l_Checked;
    check_file(l_Checked,
               Low::Util::String("func f(a: bool): int {\n  ") +
                   i_Statement + "\n  return 0\n}");

    EXPECT_EQ(statement_type(l_Checked, 0, 0), Lode::g_TypeVoid);
  }
}

TEST(CheckerWhile, BlockTypes)
{
  struct Row
  {
    const char *statements;
    Lode::TypeId type;
  };

  const Row l_Rows[] = {
      // a loop is void, so a block that ends in one is void
      {"while (a) { }", Lode::g_TypeVoid},
      {"1\n  while (a) { }", Lode::g_TypeVoid},
      {"while (a) { return 1 }", Lode::g_TypeVoid},

      // what follows a loop gives the type
      {"while (a) { }\n  3", Lode::g_TypeInt},
      {"while (a) { return 1 }\n  3", Lode::g_TypeInt},
      {"while (a) { }\n  true", Lode::g_TypeBool},

      // a return after the loop is what makes the block Never
      {"while (a) { }\n  return 1", Lode::g_TypeNever},
      {"return 1\n  while (a) { }", Lode::g_TypeNever},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.statements);

    Checked l_Checked;
    check_file(l_Checked, Low::Util::String("func f(a: bool): int {\n  ") +
                              i_Row.statements + "\n}");

    EXPECT_EQ(body_type(l_Checked, 0), i_Row.type);
  }
}

TEST(CheckerWhile, ChildrenHaveTheirOwnTypes)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: int): int {\n"
                        "  while (a < 3) { 1 }\n"
                        "  while (a) { return 2 }\n"
                        "  return 0\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::WhileStmt l_First =
      l_Checked.ast.get(body_statement(l_Checked, 0, 0))
          .as<Lode::WhileStmt>();
  EXPECT_EQ(l_Checked.result.node_types[l_First.condition.index],
            Lode::g_TypeBool);
  EXPECT_EQ(l_Checked.result.node_types[l_First.block.index],
            Lode::g_TypeInt);

  const Lode::WhileStmt l_Second =
      l_Checked.ast.get(body_statement(l_Checked, 0, 1))
          .as<Lode::WhileStmt>();
  EXPECT_EQ(l_Checked.result.node_types[l_Second.condition.index],
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Second.block.index],
            Lode::g_TypeNever);
}

TEST(CheckerWhile, AnIfInsideALoopKeepsItsType)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool): int {\n"
                        "  while (a) { if (a) { 1 } else { 2 } }\n"
                        "  return 0\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::WhileStmt l_While =
      l_Checked.ast.get(body_statement(l_Checked, 0, 0))
          .as<Lode::WhileStmt>();
  EXPECT_EQ(l_Checked.result.node_types[l_While.block.index],
            Lode::g_TypeInt);
}
