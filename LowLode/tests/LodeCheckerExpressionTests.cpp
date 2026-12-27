#include "LodeCheckerTestUtil.h"

static Lode::TypeId returned_type(const Checked &p_Checked)
{
  return p_Checked.result.node_types[return_value(p_Checked, 0, 0).index];
}

static u32 count_nodes(const Checked &p_Checked, const Lode::NodeKind p_Kind)
{
  u32 l_Count = 0;
  for (const Lode::Node &i_Node : p_Checked.ast.nodes) {
    if (i_Node.kind() == p_Kind) {
      ++l_Count;
    }
  }
  return l_Count;
}

// ---------------------------------------------------------------- operators

TEST(CheckerOps, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // clean: int arithmetic, negation, ! on int and bool
      {func_returning("a: int, b: int", "int", "a + b"), {}},
      {func_returning("a: int, b: int", "int", "a - b"), {}},
      {func_returning("a: int, b: int", "int", "a * b"), {}},
      {func_returning("a: int, b: int", "int", "a / b"), {}},
      {func_returning("a: int", "int", "(a + 1) * (a - 2) / 3"), {}},
      {func_returning("a: int", "int", "-a"), {}},
      {func_returning("a: int", "bool", "!a"), {}},
      {func_returning("b: bool", "bool", "!b"), {}},
      {func_returning("a: int", "bool", "!!a"), {}},
      {"func f(a: int): int {\n  val y = a * 2\n  val ok = !a\n  return y\n}",
       {}},

      // bool literals are bools
      {func_returning("", "bool", "true"), {}},
      {func_returning("", "bool", "false"), {}},
      {func_returning("", "bool", "!true"), {}},
      {func_returning("", "bool", "!!false"), {}},
      {"func f(): bool {\n  val ok = true\n  val b: bool = false\n"
       "  return !ok\n}",
       {}},
      {func_returning("", "int", "true"), {{DC::TypeMismatch, 1}}},
      {"func f() {\n  val x: int = true\n}", {{DC::TypeMismatch, 2}}},
      {"func f() {\n  val x: bool = 1\n}", {{DC::TypeMismatch, 2}}},
      // no arithmetic on bools, once and without a cascade
      {func_returning("", "int", "true + 1"), {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "int", "1 * false"), {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "int", "-true"), {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "int", "(true + 1) * 2"),
       {{DC::OperatorNotDefined, 1}}},

      // comparisons give bool
      {func_returning("a: int, b: int", "bool", "a < b"), {}},
      {func_returning("a: int, b: int", "bool", "a <= b"), {}},
      {func_returning("a: int, b: int", "bool", "a > b"), {}},
      {func_returning("a: int, b: int", "bool", "a >= b"), {}},
      {func_returning("a: int, b: int", "bool", "a == b"), {}},
      {func_returning("a: int, b: int", "bool", "a != b"), {}},
      {func_returning("a: bool, b: bool", "bool", "a == b"), {}},
      {func_returning("a: bool, b: bool", "bool", "a != b"), {}},
      {func_returning("", "int", "1 < 2"), {{DC::TypeMismatch, 1}}},
      {"func f() {\n  val x: int = 1 == 2\n}", {{DC::TypeMismatch, 2}}},
      {"func f(): int {\n  val ok = 1 < 2\n  return ok\n}",
       {{DC::TypeMismatch, 3}}},

      // arithmetic inside, comparison of comparisons outside
      {func_returning("a: int", "bool", "a + 1 < a * 2"), {}},
      {func_returning("a: int", "bool", "a < 1 == true"), {}},
      {func_returning("a: int", "bool", "(a < 1) != (a > 5)"), {}},
      {func_returning("a: int", "bool", "!(a < 1)"), {}},

      // ordering is only defined for ints
      {func_returning("a: bool, b: bool", "bool", "a < b"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("a: bool, b: bool", "bool", "a >= b"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "bool", "true <= 1"),
       {{DC::OperatorNotDefined, 1}}},

      // equality needs the same type on both sides
      {func_returning("", "bool", "1 == true"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "bool", "false != 0"),
       {{DC::OperatorNotDefined, 1}}},

      // chains are ordinary left to right operators; the types decide
      {func_returning("", "bool", "1 < 2 < 3"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "bool", "1 == 2 == 3"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "bool", "true == false == true"), {}},
      {func_returning("", "bool", "1 < 2 == true"), {}},

      // one mistake gives one diagnostic, even inside bigger expressions
      {func_returning("", "bool", "(1 < true) == false"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "int", "(1 < true) + 2"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("", "bool", "!(true < false)"),
       {{DC::OperatorNotDefined, 1}}},

      // literals must fit the VM's int, and -2147483648 is rejected too
      // (one rule: a literal is never negative)
      {func_returning("", "int", "2147483647"), {}},
      {func_returning("", "int", "2147483648"),
       {{DC::IntegerOutOfRange, 1}}},
      {func_returning("", "int", "99999999999"),
       {{DC::IntegerOutOfRange, 1}}},
      {func_returning("", "int", "-2147483648"),
       {{DC::IntegerOutOfRange, 1}}},
      // an out of range literal is still an int, so nothing follows from it
      {"func f() {\n  val x: int = 3000000000\n}",
       {{DC::IntegerOutOfRange, 2}}},

      // ! gives a bool
      {func_returning("a: int", "int", "!a"), {{DC::TypeMismatch, 1}}},
      {"func f(a: int) {\n  val x: int = !a\n}", {{DC::TypeMismatch, 2}}},

      // no such operator, reported once and not again by the operators around it
      {func_returning("a: int, b: bool", "int", "a + b"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("b: bool", "int", "b * b"),
       {{DC::OperatorNotDefined, 1}}},
      {func_returning("b: bool", "int", "-b"), {{DC::OperatorNotDefined, 1}}},
      {func_returning("a: int, b: bool", "int", "(a + b) * 2 - 1"),
       {{DC::OperatorNotDefined, 1}}},

      // an unknown name is Error: both sides are still checked, nothing cascades
      {func_returning("a: int", "int", "x + 1"), {{DC::UnknownName, 1}}},
      {func_returning("a: int", "int", "1 + x"), {{DC::UnknownName, 1}}},
      {func_returning("a: int", "int", "x + y"),
       {{DC::UnknownName, 1}, {DC::UnknownName, 1}}},
      {func_returning("b: bool", "int", "b + x"), {{DC::UnknownName, 1}}},
      {func_returning("a: int", "int", "-x"), {{DC::UnknownName, 1}}},
      {func_returning("a: int", "bool", "(x + 1) * 2"),
       {{DC::UnknownName, 1}}},

      // && and || take anything that works as a condition, mixed too
      {func_returning("a: bool, b: bool", "bool", "a && b"), {}},
      {func_returning("a: bool, b: bool", "bool", "a || b"), {}},
      {func_returning("a: int, b: int", "bool", "a && b"), {}},
      {func_returning("a: int, b: bool", "bool", "a || b"), {}},
      {func_returning("a: bool, b: int", "bool", "a && b"), {}},
      {func_returning("a: int, b: int", "bool", "a < b && !a || b"), {}},
      // the result is a bool, not one of the operands
      {func_returning("a: int", "int", "a && a"), {{DC::TypeMismatch, 1}}},
      {func_returning("a: int", "int", "a || a"), {{DC::TypeMismatch, 1}}},

      // void is not a condition, one diagnostic even for two bad sides
      {"func g() {}\nfunc f(): bool { return g() && true }",
       {{DC::OperatorNotDefined, 2}}},
      {"func g() {}\nfunc f(): bool { return true || g() }",
       {{DC::OperatorNotDefined, 2}}},
      {"func g() {}\nfunc f(): bool { return g() || g() }",
       {{DC::OperatorNotDefined, 2}}},

      // nothing cascades from an error inside
      {func_returning("", "bool", "x && true"), {{DC::UnknownName, 1}}},
      {func_returning("", "bool", "x || y"),
       {{DC::UnknownName, 1}, {DC::UnknownName, 1}}},
      {func_returning("", "bool", "(1 + true) && true"),
       {{DC::OperatorNotDefined, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerOps, ResultTypes)
{
  struct Row
  {
    const char *params;
    const char *expr;
    Lode::TypeId type;
  };

  const Row l_Rows[] = {
      {"a: int, b: int", "a + b", Lode::g_TypeInt},
      {"a: int", "-a", Lode::g_TypeInt},
      {"a: int", "!a", Lode::g_TypeBool},
      {"b: bool", "!b", Lode::g_TypeBool},
      {"a: int", "!!a", Lode::g_TypeBool},
      {"", "true", Lode::g_TypeBool},
      {"", "false", Lode::g_TypeBool},
      {"", "!true", Lode::g_TypeBool},
      {"a: int, b: int", "a < b", Lode::g_TypeBool},
      {"a: int, b: int", "a >= b", Lode::g_TypeBool},
      {"a: int, b: int", "a == b", Lode::g_TypeBool},
      {"a: bool, b: bool", "a != b", Lode::g_TypeBool},
      {"a: int", "a + 1 < 3 * a", Lode::g_TypeBool},
      {"a: int, b: int", "a && b", Lode::g_TypeBool},
      {"a: int, b: bool", "a || b", Lode::g_TypeBool},
      // a failed operator and an unknown name are both Error
      {"a: int, b: bool", "a + b", Lode::g_TypeError},
      {"a: int", "(x + 1) * 2", Lode::g_TypeError},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.expr);

    Checked l_Checked;
    check_file(l_Checked, func_returning(i_Row.params, "Never", i_Row.expr));

    EXPECT_EQ(returned_type(l_Checked), i_Row.type);
  }
}

TEST(CheckerOps, OperatorNotDefinedIsPlacedOnTheWholeExpression)
{
  Checked l_Checked;
  check_file(l_Checked, func_returning("a: int, b: bool", "int", "a + b"));

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::TypeChecker);
  // the expression starts at its left operand
  EXPECT_EQ(l_Diagnostic.start, 38u);
  EXPECT_EQ(l_Diagnostic.line, 1u);
  EXPECT_EQ(l_Diagnostic.col, 39u);
}

TEST(CheckerOps, EveryNodeOfAnExpressionGetsAType)
{
  Checked l_Checked;
  check_file(l_Checked, func_returning("a: int", "int", "a + 2 * 3"));

  EXPECT_TRUE(l_Checked.ok);

  const Lode::NodeId l_Sum = return_value(l_Checked, 0, 0);
  const Lode::BinaryExpr &l_Add =
      l_Checked.ast.get(l_Sum).as<Lode::BinaryExpr>();
  const Lode::BinaryExpr &l_Mul =
      l_Checked.ast.get(l_Add.rhs).as<Lode::BinaryExpr>();

  EXPECT_EQ(l_Checked.result.node_types[l_Sum.index], Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Add.lhs.index], Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Add.rhs.index], Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Mul.lhs.index], Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.node_types[l_Mul.rhs.index], Lode::g_TypeInt);
}

TEST(CheckerOps, OperatorResultIsInferredIntoALocal)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: int): int {\n"
                        "  val y = a * 2\n"
                        "  val ok = !a\n"
                        "  return y\n"
                        "}");

  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 1)).type,
            Lode::g_TypeBool);
}

TEST(CheckerOps, BoolLiteralIsInferredIntoALocal)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): bool {\n"
                        "  val ok = true\n"
                        "  return !ok\n"
                        "}");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeBool);
}

// -------------------------------------------------------------------- calls

TEST(CheckerCalls, Diagnostics)
{
  const char *l_Add = "func add(a: int, b: int): int { return 0 }\n";
  const char *l_One = "func one(): int { return 1 }\n";

  const DiagnosticCase l_Cases[] = {
      // clean
      {Low::Util::String(l_Add) + "func main(): int { return add(1, 2) }",
       {}},
      {"func main(): int { return add(1, 2) }\n" + Low::Util::String(l_Add),
       {}},
      {"func f(a: int): int { return f(a) }", {}},
      {"func f(a: int): int { return g(a) }\n"
       "func g(a: int): int { return f(a) }",
       {}},
      {Low::Util::String(l_One) + "func main(): int { return one() }", {}},
      {"func hello(a: int) {}\nfunc main() { hello(5) }", {}},
      {Low::Util::String(l_One) +
           "func main(): int {\n  val x = one()\n  return x\n}",
       {}},
      {Low::Util::String(l_One) +
           "func main(a: int): int { return one() * a + 1 }",
       {}},
      {Low::Util::String(l_Add) +
           "func main(): int { return add(add(1, 2), add(3, 4)) }",
       {}},
      {Low::Util::String(l_Add) +
           "func twice(a: int): int { return add(a, a) }",
       {}},

      // the arguments do not fit
      {Low::Util::String(l_Add) + "func main(): int { return add(1) }",
       {{DC::NoMatchingFunction, 2}}},
      {Low::Util::String(l_Add) + "func main(): int { return add(1, 2, 3) }",
       {{DC::NoMatchingFunction, 2}}},
      {Low::Util::String(l_Add) + "func main(): int { return add() }",
       {{DC::NoMatchingFunction, 2}}},
      {Low::Util::String(l_Add) +
           "func main(flag: bool): int { return add(1, flag) }",
       {{DC::NoMatchingFunction, 2}}},

      // nothing to call
      {"func main(): int { return nothing(1) }", {{DC::UnknownName, 1}}},
      {"func main() { nothing(5) }", {{DC::UnknownName, 1}}},
      {"func f(a: int): int { return a(1) }", {{DC::NotCallable, 1}}},
      {"func f(): int {\n  val x = 1\n  return x(2)\n}",
       {{DC::NotCallable, 3}}},
      {"func f(a: int): int { return (a + 1)(2) }", {{DC::NotCallable, 1}}},

      // the arguments are checked in every case, and a failed call is Error
      {"func main(): int { return nothing(x) }",
       {{DC::UnknownName, 1}, {DC::UnknownName, 1}}},
      {Low::Util::String(l_Add) + "func main(): int { return add(x, 1) }",
       {{DC::UnknownName, 2}}},
      {Low::Util::String(l_Add) +
           "func main(flag: bool): int { return add(1 + flag, 2) }",
       {{DC::OperatorNotDefined, 2}}},
      {"func f(): bool {\n  val x = nothing(1)\n  return x\n}",
       {{DC::UnknownName, 2}}},

      // the callee's return type is what gets compared
      {Low::Util::String(l_One) + "func f(): bool { return one() }",
       {{DC::TypeMismatch, 2}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerCalls, CallResolvesToTheFunction)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: int): int { return 0 }\n"
                        "func main(): int { return add(1, 2) }");

  const Lode::NodeId l_Call = return_value(l_Checked, 1, 0);

  // the id sits on the call node, the type is the return type
  EXPECT_EQ(l_Checked.result.node_functions[l_Call.index],
            item_function(l_Checked, 0));
  EXPECT_EQ(l_Checked.result.node_types[l_Call.index], Lode::g_TypeInt);

  const Lode::CallExpr &l_Expr =
      l_Checked.ast.get(l_Call).as<Lode::CallExpr>();

  // the arguments got their types, the name has no symbol of its own
  for (const Lode::NodeId i_Arg :
       l_Checked.ast.get_children(l_Expr.arguments)) {
    EXPECT_EQ(l_Checked.result.node_types[i_Arg.index], Lode::g_TypeInt);
  }
  EXPECT_FALSE(
      l_Checked.result.node_symbols[l_Expr.callee.index].is_valid());
}

TEST(CheckerCalls, ForwardCallsAndRecursionPointAtTheRightFunction)
{
  Checked l_Checked;
  check_file(l_Checked, "func main(): int { return add(1, 2) }\n"
                        "func add(a: int, b: int): int { return add(a, b) }");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_EQ(l_Checked.result
                .node_functions[return_value(l_Checked, 0, 0).index],
            item_function(l_Checked, 1));
  EXPECT_EQ(l_Checked.result
                .node_functions[return_value(l_Checked, 1, 0).index],
            item_function(l_Checked, 1));
}

TEST(CheckerCalls, CallAsAStatementIsVoid)
{
  Checked l_Checked;
  check_file(l_Checked, "func hello(a: int) {}\n"
                        "func main() { hello(5) }");

  const Lode::NodeId l_Call = body_statement(l_Checked, 1, 0);
  EXPECT_EQ(l_Checked.result.node_functions[l_Call.index],
            item_function(l_Checked, 0));
  EXPECT_EQ(l_Checked.result.node_types[l_Call.index], Lode::g_TypeVoid);
}

TEST(CheckerCalls, NestedCallsAllResolve)
{
  Checked l_Checked;
  check_file(l_Checked,
             "func add(a: int, b: int): int { return 0 }\n"
             "func main(): int { return add(add(1, 2), add(3, 4)) }");

  EXPECT_EQ(count_nodes(l_Checked, Lode::NodeKind::CallExpr), 3u);
  for (u32 i = 0; i < l_Checked.ast.nodes.size(); ++i) {
    if (l_Checked.ast.nodes[i].kind() == Lode::NodeKind::CallExpr) {
      EXPECT_EQ(l_Checked.result.node_functions[i],
                item_function(l_Checked, 0));
      EXPECT_EQ(l_Checked.result.node_types[i], Lode::g_TypeInt);
    }
  }
}

TEST(CheckerCalls, ResultIsInferredIntoALocal)
{
  Checked l_Checked;
  check_file(l_Checked, "func one(): int { return 1 }\n"
                        "func main(): int {\n"
                        "  val x = one()\n"
                        "  return x\n"
                        "}");

  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 1, 0)).type,
            Lode::g_TypeInt);
}

TEST(CheckerCalls, NoMatchingFunctionIsPlacedOnTheWholeCall)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: int): int { return 0 }\n"
                        "func main(): int { return add(1) }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::TypeChecker);
  EXPECT_EQ(l_Diagnostic.start, 69u);
  EXPECT_EQ(l_Diagnostic.line, 2u);
  EXPECT_EQ(l_Diagnostic.col, 27u);

  // the failed call is Error, without a function
  const Lode::NodeId l_Call = return_value(l_Checked, 1, 0);
  EXPECT_FALSE(l_Checked.result.node_functions[l_Call.index].is_valid());
  EXPECT_EQ(l_Checked.result.node_types[l_Call.index], Lode::g_TypeError);
}

TEST(CheckerCalls, UnknownFunctionIsPlacedOnTheNameOnly)
{
  Checked l_Checked;
  check_file(l_Checked, "func main(): int { return nothing(1) }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].length, 7u);
  EXPECT_EQ(returned_type(l_Checked), Lode::g_TypeError);
}

TEST(CheckerCalls, UnknownArgumentStillResolvesTheCall)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: int): int { return 0 }\n"
                        "func main(): int { return add(x, 1) }");

  // Error fits any parameter: the call resolves, one message for x
  const Lode::NodeId l_Call = return_value(l_Checked, 1, 0);
  EXPECT_EQ(l_Checked.result.node_functions[l_Call.index],
            item_function(l_Checked, 0));
  EXPECT_EQ(l_Checked.result.node_types[l_Call.index], Lode::g_TypeInt);
}

TEST(CheckerCalls, SnippetFunctionCallingItself)
{
  Checked l_Checked;
  check_snippet(l_Checked, "func f(a: int): int { return f(a) }");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_TRUE(l_Checked.diagnostics.empty());
}
