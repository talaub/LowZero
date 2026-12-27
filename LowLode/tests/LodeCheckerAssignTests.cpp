#include "LodeCheckerTestUtil.h"

// The type the checker gave the n-th statement of the n-th function
static Lode::TypeId statement_type(const Checked &p_Checked,
                                   const u32 p_Item, const u32 p_Stmt)
{
  return p_Checked.result
      .node_types[body_statement(p_Checked, p_Item, p_Stmt).index];
}

// The assignment in the n-th statement of the first function
static Lode::AssignExpr assignment(const Checked &p_Checked,
                                   const u32 p_Stmt)
{
  return p_Checked.ast.get(body_statement(p_Checked, 0, p_Stmt))
      .as<Lode::AssignExpr>();
}

TEST(CheckerAssign, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // a var takes a value of its own type
      {"func f() {\n  var x = 1\n  x = 2\n}", {}},
      {"func f() {\n  var x = true\n  x = false\n}", {}},
      {"func f() {\n  var x: int\n  x = 2\n}", {}},
      {"func f() {\n  var x = 1\n  x = x + 1\n}", {}},
      {"func f() {\n  var x = 1\n  (x) = 2\n}", {}},
      {"func g(): int { return 1 }\nfunc f() {\n  var x = 0\n  x = g()\n}",
       {}},

      // val locals and parameters cannot be assigned
      {"func f() {\n  val x = 1\n  x = 2\n}", {{DC::ImmutableAssign, 3}}},
      {"func f(a: int) {\n  a = 2\n}", {{DC::ImmutableAssign, 2}}},

      // the value has to fit the target
      {"func f() {\n  var x = 1\n  x = true\n}", {{DC::TypeMismatch, 3}}},
      {"func f() {\n  var x = true\n  x = 1\n}", {{DC::TypeMismatch, 3}}},
      {"func g() {}\nfunc f() {\n  var x = 1\n  x = g()\n}",
       {{DC::TypeMismatch, 4}}},
      // two mistakes, two diagnostics
      {"func f() {\n  val x = 1\n  x = true\n}",
       {{DC::TypeMismatch, 3}, {DC::ImmutableAssign, 3}}},

      // only names can be assigned for now
      {"func f() {\n  1 = 2\n}", {{DC::NotAssignable, 2}}},
      {"func f() {\n  true = 2\n}", {{DC::NotAssignable, 2}}},
      {"func f(a: int) {\n  a + 1 = 2\n}", {{DC::NotAssignable, 2}}},
      {"func f(a: int) {\n  -a = 2\n}", {{DC::NotAssignable, 2}}},
      {"func g(): int { return 1 }\nfunc f() {\n  g() = 2\n}",
       {{DC::NotAssignable, 3}}},
      // the value is checked even if the target is wrong
      {"func f() {\n  1 = nope\n}",
       {{DC::UnknownName, 2}, {DC::NotAssignable, 2}}},

      // unknown names are reported once and nothing follows from them
      {"func f() {\n  x = 1\n}", {{DC::UnknownName, 2}}},
      {"func f() {\n  var x = 1\n  x = nope\n}", {{DC::UnknownName, 3}}},
      {"func f() {\n  x = y\n}",
       {{DC::UnknownName, 2}, {DC::UnknownName, 2}}},
      {"func f() {\n  var x = nope\n  x = 1\n}", {{DC::UnknownName, 2}}},
      // a function name is not a variable
      {"func g() {}\nfunc f() {\n  g = 1\n}", {{DC::UnknownName, 3}}},

      // an assignment is an expression
      {"func f() {\n  var x = 1\n  var y = 2\n  x = y = 3\n}", {}},
      {"func f() {\n  var x = 1\n  val y = x = 2\n}", {}},
      {"func f(): int {\n  var x = 1\n  return x = 2\n}", {}},
      {"func f(): bool {\n  var x = 1\n  return x = 2\n}",
       {{DC::TypeMismatch, 3}}},
      {"func g(a: int) {}\nfunc f() {\n  var x = 1\n  g((x = 2))\n}", {}},
      {"func f() {\n  var x = 1\n  val y = 2\n  x = y = 3\n}",
       {{DC::ImmutableAssign, 4}}},

      // scopes: the innermost name counts
      {"func f(a: bool) {\n  var x = 1\n  if (a) { x = 2 }\n}", {}},
      {"func f(a: bool) {\n  var x = 1\n  while (a) x = 2\n}", {}},
      {"func f(a: bool) {\n  val x = 1\n  if (a) { var x = 2\n x = 3 }\n}",
       {}},
      {"func f(a: bool) {\n  var x = 1\n  if (a) { val x = 2\n x = 3 }\n}",
       {{DC::ImmutableAssign, 4}}},
      {"func f(a: bool) {\n  if (a) { var x = 1 }\n  x = 2\n}",
       {{DC::UnknownName, 3}}},

      // an assignment is not a return
      {"func f(): int {\n  var x = 1\n  x = 2\n}", {{DC::MissingReturn, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerAssign, CompoundDiagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // all four work on ints
      {"func f() {\n  var x = 1\n  x += 2\n}", {}},
      {"func f() {\n  var x = 1\n  x -= 2\n}", {}},
      {"func f() {\n  var x = 1\n  x *= 2\n}", {}},
      {"func f() {\n  var x = 1\n  x /= 2\n}", {}},
      {"func f() {\n  var x = 1\n  x += x\n}", {}},
      {"func g(): int { return 1 }\nfunc f() {\n  var x = 0\n  x += g()\n}",
       {}},

      // no operator for these types, and only that is reported
      {"func f() {\n  var x = true\n  x += true\n}",
       {{DC::OperatorNotDefined, 3}}},
      {"func f() {\n  var x = true\n  x -= 1\n}",
       {{DC::OperatorNotDefined, 3}}},
      {"func f() {\n  var x = 1\n  x *= true\n}",
       {{DC::OperatorNotDefined, 3}}},
      {"func f() {\n  var x = 1\n  x /= false\n}",
       {{DC::OperatorNotDefined, 3}}},
      {"func g() {}\nfunc f() {\n  var x = 1\n  x += g()\n}",
       {{DC::OperatorNotDefined, 4}}},

      // the target rules are the same as for =
      {"func f() {\n  val x = 1\n  x += 2\n}", {{DC::ImmutableAssign, 3}}},
      {"func f(a: int) {\n  a -= 2\n}", {{DC::ImmutableAssign, 2}}},
      {"func f() {\n  val x = 1\n  x += true\n}",
       {{DC::OperatorNotDefined, 3}, {DC::ImmutableAssign, 3}}},
      {"func f() {\n  1 += 2\n}", {{DC::NotAssignable, 2}}},
      {"func f(a: int) {\n  a + 1 *= 2\n}", {{DC::NotAssignable, 2}}},

      // an earlier mistake is not reported a second time
      {"func f() {\n  x += 1\n}", {{DC::UnknownName, 2}}},
      {"func f() {\n  var x = 1\n  x += nope\n}", {{DC::UnknownName, 3}}},
      {"func f() {\n  x += y\n}",
       {{DC::UnknownName, 2}, {DC::UnknownName, 2}}},
      {"func f() {\n  var x = nope\n  x += 1\n}", {{DC::UnknownName, 2}}},

      // a compound assignment is an expression too
      {"func f() {\n  var x = 1\n  var y = 2\n  x = y += 3\n}", {}},
      {"func f() {\n  var x = 1\n  var y = 2\n  x += y += 3\n}", {}},
      {"func f(): int {\n  var x = 1\n  return x += 2\n}", {}},
      {"func f(): bool {\n  var x = 1\n  return x += 2\n}",
       {{DC::TypeMismatch, 3}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerAssign, AMissingOperatorPointsAtTheAssignment)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n  var x = true\n  x += true\n}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Node &l_Node =
      l_Checked.ast.get(body_statement(l_Checked, 0, 1));

  EXPECT_EQ(l_Checked.diagnostics[0].start, l_Node.start);
  EXPECT_EQ(l_Checked.diagnostics[0].length, l_Node.length);
}

TEST(CheckerAssign, TheTypeIsTheTargetsType)
{
  struct Row
  {
    const char *statement;
    Lode::TypeId type;
  };

  // i is a var int, b is a var bool, c is a val int
  const Row l_Rows[] = {
      {"i = 2", Lode::g_TypeInt},
      {"b = false", Lode::g_TypeBool},

      // a mistake elsewhere does not change what the target is
      {"c = 2", Lode::g_TypeInt},
      {"i = true", Lode::g_TypeInt},
      {"b = 1", Lode::g_TypeBool},
      {"i = nope", Lode::g_TypeInt},

      // compound assignments follow the same rule
      {"i += 2", Lode::g_TypeInt},
      {"c += 2", Lode::g_TypeInt},
      {"i += true", Lode::g_TypeInt},
      {"b += true", Lode::g_TypeBool},
      {"i += nope", Lode::g_TypeInt},

      // without a usable target there is no type
      {"nope = 1", Lode::g_TypeError},
      {"1 = 2", Lode::g_TypeError},
      {"nope += 1", Lode::g_TypeError},
      {"1 += 2", Lode::g_TypeError},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.statement);

    Checked l_Checked;
    check_file(l_Checked,
               Low::Util::String("func f() {\n  var i = 1\n  var b = true\n"
                                 "  val c = 1\n  ") +
                   i_Row.statement + "\n}");

    EXPECT_EQ(statement_type(l_Checked, 0, 3), i_Row.type);
  }
}

TEST(CheckerAssign, BothSidesAreAnnotated)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n  var x = 1\n  x = 2\n}");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::AssignExpr l_Assign = assignment(l_Checked, 1);

  EXPECT_EQ(l_Checked.result.node_types[l_Assign.target.index],
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Assign.value.index],
            Lode::g_TypeInt);
  // the compiler finds the slot to store into through this
  EXPECT_EQ(l_Checked.result.node_symbols[l_Assign.target.index],
            local_symbol(l_Checked, 0, 0));
}

TEST(CheckerAssign, TheValueIsAnnotatedForABadTarget)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n  1 = 2\n}");

  EXPECT_FALSE(l_Checked.ok);
  EXPECT_EQ(
      l_Checked.result.node_types[assignment(l_Checked, 0).value.index],
      Lode::g_TypeInt);
}

TEST(CheckerAssign, TargetProblemsPointAtTheTarget)
{
  const char *l_Sources[] = {
      "func f() {\n  val x = 1\n  x = 2\n}",
      "func f() {\n  val x = 1\n  x + 1 = 2\n}",
  };

  for (const char *i_Source : l_Sources) {
    SCOPED_TRACE(i_Source);

    Checked l_Checked;
    check_file(l_Checked, i_Source);

    ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

    const Lode::Node &l_Target =
        l_Checked.ast.get(assignment(l_Checked, 1).target);

    EXPECT_EQ(l_Checked.diagnostics[0].start, l_Target.start);
    EXPECT_EQ(l_Checked.diagnostics[0].length, l_Target.length);
  }
}

TEST(CheckerIncDec, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // all four work on a var int
      {"func f() {\n  var x = 1\n  x++\n}", {}},
      {"func f() {\n  var x = 1\n  x--\n}", {}},
      {"func f() {\n  var x = 1\n  ++x\n}", {}},
      {"func f() {\n  var x = 1\n  --x\n}", {}},
      {"func f() {\n  var x = 1\n  (x)++\n}", {}},

      // they are expressions
      {"func f(): int {\n  var x = 1\n  return x++\n}", {}},
      {"func f() {\n  var x = 1\n  val y = ++x + x--\n}", {}},
      {"func f(a: bool) {\n  var x = 1\n  if (a) x++ else x--\n}", {}},
      {"func f() {\n  var x = 9\n  while (x--) { }\n}", {}},
      {"func f(): bool {\n  var x = 1\n  return x++\n}",
       {{DC::TypeMismatch, 3}}},

      // only ints
      {"func f() {\n  var x = true\n  x++\n}", {{DC::OperatorNotDefined, 3}}},
      {"func f() {\n  var x = true\n  --x\n}", {{DC::OperatorNotDefined, 3}}},

      // the target has to be a mutable name
      {"func f() {\n  val x = 1\n  x++\n}", {{DC::ImmutableAssign, 3}}},
      {"func f(a: int) {\n  --a\n}", {{DC::ImmutableAssign, 2}}},
      {"func f() {\n  val x = true\n  x++\n}",
       {{DC::OperatorNotDefined, 3}, {DC::ImmutableAssign, 3}}},
      {"func f() {\n  5++\n}", {{DC::NotAssignable, 2}}},
      {"func f() {\n  ++true\n}", {{DC::NotAssignable, 2}}},
      {"func f(a: int) {\n  ++(a + 1)\n}", {{DC::NotAssignable, 2}}},
      {"func g(): int { return 1 }\nfunc f() {\n  g()++\n}",
       {{DC::NotAssignable, 3}}},
      // the result of x++ is a value, not a variable
      {"func f() {\n  var x = 1\n  x++ ++\n}", {{DC::NotAssignable, 3}}},

      // an earlier mistake is not reported a second time
      {"func f() {\n  x++\n}", {{DC::UnknownName, 2}}},
      {"func f() {\n  var x = nope\n  x++\n}", {{DC::UnknownName, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerIncDec, TheTypeIsTheOperandsType)
{
  struct Row
  {
    const char *statement;
    Lode::TypeId type;
  };

  // i is a var int, b is a var bool, c is a val int
  const Row l_Rows[] = {
      {"i++", Lode::g_TypeInt},
      {"--i", Lode::g_TypeInt},
      {"c++", Lode::g_TypeInt},
      {"b++", Lode::g_TypeBool},
      {"nope++", Lode::g_TypeError},
      {"5++", Lode::g_TypeError},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.statement);

    Checked l_Checked;
    check_file(l_Checked,
               Low::Util::String("func f() {\n  var i = 1\n  var b = true\n"
                                 "  val c = 1\n  ") +
                   i_Row.statement + "\n}");

    EXPECT_EQ(statement_type(l_Checked, 0, 3), i_Row.type);
  }
}

TEST(CheckerIncDec, TheOperandIsAnnotated)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n  var x = 1\n  x++\n}");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::IncExpr l_Inc =
      l_Checked.ast.get(body_statement(l_Checked, 0, 1))
          .as<Lode::IncExpr>();

  EXPECT_EQ(l_Checked.result.node_types[l_Inc.operand.index],
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_symbols[l_Inc.operand.index],
            local_symbol(l_Checked, 0, 0));
}
