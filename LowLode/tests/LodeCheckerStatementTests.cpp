#include "LodeCheckerTestUtil.h"

TEST(CheckerReturn, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // clean
      {"func f(a: int): int { return a }", {}},
      {"func f(): int { return 5 }", {}},
      {"func f(a: bool): bool { return a }", {}},
      {"func f(a: int): int {\n  return a\n  return 5\n}", {}},
      {"func f() { return }", {}},

      // a non-void function needs a return among its top-level statements
      {"func f(): int {}", {{DC::MissingReturn, 1}}},
      {"func f(): bool {\n  val x = 1\n}", {{DC::MissingReturn, 1}}},
      {"func f(): int {\n  val x = 1\n  return x\n}", {}},
      // a void function and an unknown return type are not reported
      {"func f() { val x = 1 }", {}},
      {"func f(): foo {}", {{DC::UnknownType, 1}}},
      // a bare return counts, so the mismatch is the only message
      {"func f(): int { return }", {{DC::TypeMismatch, 1}}},

      // wrong type
      {"func f(a: bool): int { return a }", {{DC::TypeMismatch, 1}}},
      {"func f(): bool { return 5 }", {{DC::TypeMismatch, 1}}},
      {"func f() { return 5 }", {{DC::TypeMismatch, 1}}},
      {"func f(): int { return }", {{DC::TypeMismatch, 1}}},

      // unknown name: Error fits any return type, so only one message
      {"func f(): int { return x }", {{DC::UnknownName, 1}}},
      {"func f(): bool { return x }", {{DC::UnknownName, 1}}},
      {"func f(a: int): int { return a }\nfunc g(): int { return a }",
       {{DC::UnknownName, 2}}},

      // unknown return type: no mismatch on top of it, the value is still checked
      {"func f(): foo { return 5 }", {{DC::UnknownType, 1}}},
      {"func f(): foo { return }", {{DC::UnknownType, 1}}},
      {"func f(): foo { return x }",
       {{DC::UnknownType, 1}, {DC::UnknownName, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerReturn, ReturnedNameResolvesToTheParameter)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: int): int { return a }");

  const Lode::NodeId l_Value = return_value(l_Checked, 0, 0);

  EXPECT_EQ(l_Checked.result.node_types[l_Value.index], Lode::g_TypeInt);

  const Lode::SymbolId l_Resolved =
      l_Checked.result.node_symbols[l_Value.index];
  ASSERT_TRUE(l_Resolved.is_valid());
  EXPECT_EQ(l_Resolved,
            l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index]);
}

TEST(CheckerReturn, MismatchIsPlacedOnTheValue)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool): int { return a }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::TypeChecker);
  // on the returned value, not on the return keyword
  EXPECT_EQ(l_Diagnostic.start, 30u);
  EXPECT_EQ(l_Diagnostic.length, 1u);
  EXPECT_EQ(l_Diagnostic.line, 1u);
  EXPECT_EQ(l_Diagnostic.col, 31u);
}

TEST(CheckerReturn, BareReturnMismatchIsPlacedOnTheStatement)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): int { return }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].start, 16u);
  EXPECT_EQ(l_Checked.diagnostics[0].col, 17u);
}

TEST(CheckerReturn, UnknownNameIsPlacedOnTheNameAndIsError)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): int { return x }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.start, 23u);
  EXPECT_EQ(l_Diagnostic.length, 1u);
  EXPECT_EQ(l_Diagnostic.col, 24u);

  const Lode::NodeId l_Value = return_value(l_Checked, 0, 0);
  EXPECT_FALSE(l_Checked.result.node_symbols[l_Value.index].is_valid());
  EXPECT_EQ(l_Checked.result.node_types[l_Value.index], Lode::g_TypeError);
}

TEST(CheckerVar, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // clean
      {"func f() {\n  val x: int = 5\n}", {}},
      {"func f(): int {\n  val x = 5\n  val y = x\n  return y\n}", {}},
      {"func f(a: bool): bool {\n  val x = a\n  return x\n}", {}},
      {"func f() {\n  var hp: int\n  val flag: bool\n}", {}},
      {"func f(x: int): int {\n  val x = x\n  return x\n}", {}},
      {"func f(a: bool): int {\n  val a = 1\n  return a\n}", {}},
      {"func a() {\n  val x = 1\n}\nfunc b() {\n  val x = 2\n}", {}},

      // types
      {"func f(): bool {\n  val x = 5\n  return x\n}",
       {{DC::TypeMismatch, 3}}},
      {"func f() {\n  val x: bool = 5\n}", {{DC::TypeMismatch, 2}}},

      // void is not a type for a variable, with or without an initializer
      {"func f() {\n  val x: void\n}", {{DC::VoidValue, 2}}},
      {"func f() {\n  var x: void\n}", {{DC::VoidValue, 2}}},
      {"func f() {\n  val x: void = 5\n}", {{DC::VoidValue, 2}}},
      // the annotation is Error afterwards, so the variable adds nothing
      {"func f(): int {\n  val x: void\n  return x\n}",
       {{DC::VoidValue, 2}}},

      // a call that returns nothing has no value to store, annotated or not
      {"func g() {}\nfunc f() {\n  val x = g()\n}", {{DC::VoidValue, 3}}},
      {"func g() {}\nfunc f() {\n  val x: int = g()\n}",
       {{DC::VoidValue, 3}}},
      // two separate mistakes: the annotation and the initializer
      {"func g() {}\nfunc f() {\n  val x: void = g()\n}",
       {{DC::VoidValue, 3}, {DC::VoidValue, 3}}},
      // the variable is Error afterwards, so using it adds nothing
      {"func g() {}\nfunc f(): int {\n  val x = g()\n  return x\n}",
       {{DC::VoidValue, 3}}},

      // returning a void call from a void function is fine, from an int one it is not
      {"func g() {}\nfunc f() { return g() }", {}},
      {"func g() {}\nfunc f(): int { return g() }",
       {{DC::TypeMismatch, 2}}},

      // defaults and inference
      {"func f() {\n  val x: Never\n}", {{DC::NoDefaultValue, 2}}},
      {"func f() {\n  val x\n}", {{DC::CannotInferType, 2}}},
      {"func f(): int {\n  val x\n  return x\n}",
       {{DC::CannotInferType, 2}}},

      // unknown names and types: Error, so nothing follows from them
      {"func f(): int {\n  val x: foo\n  return x\n}",
       {{DC::UnknownType, 2}}},
      {"func f() {\n  val x = y\n  val z: int = x\n}",
       {{DC::UnknownName, 2}}},
      {"func f() {\n  val x = x\n}", {{DC::UnknownName, 2}}},

      // duplicates
      {"func f(): int {\n  val x = 1\n  val x = 2\n  return x\n}",
       {{DC::DuplicateName, 3}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerVar, TypeIsInferredFromTheInitializer)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): int {\n"
                        "  val x = 5\n"
                        "  return x\n"
                        "}");

  const Lode::SymbolId l_Id = local_symbol(l_Checked, 0, 0);
  ASSERT_TRUE(l_Id.is_valid());

  const Lode::Symbol &l_Symbol = l_Checked.result.symbols.get(l_Id);
  EXPECT_EQ(l_Checked.names.get_string(l_Symbol.name), "x");
  EXPECT_EQ(l_Symbol.kind, Lode::SymbolKind::Local);
  EXPECT_EQ(l_Symbol.type, Lode::g_TypeInt);
  EXPECT_EQ(l_Symbol.declaration, body_statement(l_Checked, 0, 0));
  EXPECT_EQ(l_Checked.result
                .node_types[body_statement(l_Checked, 0, 0).index],
            Lode::g_TypeInt);

  // the later use resolves to this very symbol
  EXPECT_EQ(l_Checked.result
                .node_symbols[return_value(l_Checked, 0, 1).index],
            l_Id);
}

TEST(CheckerVar, VarIsMutableAndValIsNot)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  var a = 1\n"
                        "  val b = 2\n"
                        "}");

  EXPECT_TRUE(
      l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).is_mutable);
  EXPECT_FALSE(
      l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 1)).is_mutable);
}

TEST(CheckerVar, DeclaredTypeWithoutInitializerGivesTheType)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: bool) {\n"
                        "  var hp: int\n"
                        "  val flag: bool\n"
                        "  val copy = a\n"
                        "}");

  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeInt);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 1)).type,
            Lode::g_TypeBool);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 2)).type,
            Lode::g_TypeBool);
}

TEST(CheckerVar, MismatchIsPlacedOnTheInitializerAndTheAnnotationWins)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  val x: bool = 5\n"
                        "}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].start, 27u);
  EXPECT_EQ(l_Checked.diagnostics[0].line, 2u);
  EXPECT_EQ(l_Checked.diagnostics[0].col, 17u);

  // so later uses do not cascade
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeBool);
}

TEST(CheckerVar, NoDefaultValueIsPlacedOnTheAnnotation)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  val x: Never\n"
                        "}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].start, 20u);
  EXPECT_EQ(l_Checked.diagnostics[0].length, 5u);
  EXPECT_EQ(l_Checked.diagnostics[0].col, 10u);
}

TEST(CheckerVar, VoidAnnotationIsPlacedOnTheTypeAndTheVariableIsError)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  val x: void\n"
                        "}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].start, 20u);
  EXPECT_EQ(l_Checked.diagnostics[0].length, 4u);
  EXPECT_EQ(l_Checked.diagnostics[0].col, 10u);

  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeError);
}

TEST(CheckerVar, CannotInferIsPlacedOnTheDeclarationAndIsError)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  val x\n"
                        "}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].start, 13u);
  EXPECT_EQ(l_Checked.diagnostics[0].line, 2u);
  EXPECT_EQ(l_Checked.diagnostics[0].col, 3u);
  EXPECT_EQ(l_Checked.result.symbols.get(local_symbol(l_Checked, 0, 0)).type,
            Lode::g_TypeError);
}

TEST(CheckerVar, InitializerSeesTheOuterNameOfTheSameSpelling)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(x: int): int {\n"
                        "  val x = x\n"
                        "  return x\n"
                        "}");

  const Lode::SymbolId l_Param =
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index];
  const Lode::SymbolId l_Local = local_symbol(l_Checked, 0, 0);
  const Lode::VarDecl &l_Decl =
      l_Checked.ast.get(body_statement(l_Checked, 0, 0)).as<Lode::VarDecl>();

  EXPECT_NE(l_Param, l_Local);
  // the x on the right is the parameter, the x in the return is the local
  EXPECT_EQ(l_Checked.result.node_symbols[l_Decl.initializer.index], l_Param);
  EXPECT_EQ(l_Checked.result
                .node_symbols[return_value(l_Checked, 0, 1).index],
            l_Local);
}

TEST(CheckerVar, DuplicateKeepsBothSymbolsAndLaterUsesSeeTheFirst)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): int {\n"
                        "  val x = 1\n"
                        "  val x = 2\n"
                        "  return x\n"
                        "}");

  const Lode::SymbolId l_First = local_symbol(l_Checked, 0, 0);
  const Lode::SymbolId l_Second = local_symbol(l_Checked, 0, 1);
  EXPECT_TRUE(l_First.is_valid());
  EXPECT_TRUE(l_Second.is_valid());
  EXPECT_NE(l_First, l_Second);
  EXPECT_EQ(l_Checked.result
                .node_symbols[return_value(l_Checked, 0, 2).index],
            l_First);
}

TEST(CheckerVar, NamelessDeclarationsAreNotDuplicates)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {\n"
                        "  val = 1\n"
                        "  val = 2\n"
                        "}");

  // the parser complained about the missing names, the checker stays quiet
  EXPECT_FALSE(l_Checked.parse_diagnostics.empty());
  EXPECT_TRUE(l_Checked.diagnostics.empty());
  EXPECT_FALSE(local_symbol(l_Checked, 0, 0).is_valid());
  EXPECT_FALSE(local_symbol(l_Checked, 0, 1).is_valid());
}
