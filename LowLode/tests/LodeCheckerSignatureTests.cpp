#include "LodeCheckerTestUtil.h"

TEST(CheckerSignatures, Diagnostics)
{
  const DiagnosticCase l_Cases[] = {
      // clean
      {"", {}},
      {"val x = 1\nvar y = 2", {}},
      {"func f() {}", {}},
      {"func add(a: int, b: int): int { return 0 }", {}},
      {"func a(x: int) {}\nfunc b(x: int) {}\nfunc c(x: bool, y: int) {}",
       {}},

      // overloads: the parameter types are the identity
      {"func f(a: int) {}\nfunc f(a: bool) {}", {}},
      {"func f(a: int) {}\nfunc f() {}", {}},

      // same name and parameter types: the return type and names do not matter
      {"func f(a: int) {}\nfunc f(a: int) {}",
       {{DC::DuplicateFunction, 2}}},
      {"func f(a: int): int { return 0 }\n"
       "func f(b: int): bool { return !b }",
       {{DC::DuplicateFunction, 2}}},
      // the duplicate's body is still checked
      {"func f() {}\nfunc f() { return x }",
       {{DC::DuplicateFunction, 2}, {DC::UnknownName, 2}}},

      // unknown types, one message per mistake
      {"func g(a: foo) {}", {{DC::UnknownType, 1}}},
      {"func g(): bar {}", {{DC::UnknownType, 1}}},
      {"func f(a: foo, b: foo): foo {}",
       {{DC::UnknownType, 1}, {DC::UnknownType, 1}, {DC::UnknownType, 1}}},
      {"func a() {}\nfunc b(x: nope) {}\n\nfunc c(): other {}",
       {{DC::UnknownType, 2}, {DC::UnknownType, 4}}},

      // void is only a return type
      {"func f(): void {}", {}},
      {"func g(a: void) {}", {{DC::VoidValue, 1}}},
      {"func g(a: int, b: void, c: void) {}",
       {{DC::VoidValue, 1}, {DC::VoidValue, 1}}},
      // the parameter is Error afterwards, so using it adds nothing
      {"func g(a: void): int { return a }", {{DC::VoidValue, 1}}},

      // duplicate parameters
      {"func f(a: int, a: int) {}", {{DC::DuplicateName, 1}}},
      {"func f(a: int, a: int, a: int) {}",
       {{DC::DuplicateName, 1}, {DC::DuplicateName, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    expect_diagnostics(i_Case);
  }
}

TEST(CheckerSignatures, FunctionWithParametersAndReturnType)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: int): int {}");

  const Lode::FunctionId l_Id = item_function(l_Checked, 0);
  ASSERT_TRUE(l_Id.is_valid());

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(l_Id);

  EXPECT_EQ(l_Checked.names.get_string(l_Signature.name), "add");
  ASSERT_EQ(l_Signature.parameters.size(), 2u);
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeInt);
  EXPECT_EQ(l_Signature.parameters[1], Lode::g_TypeInt);
  EXPECT_EQ(l_Signature.return_type, Lode::g_TypeInt);
}

TEST(CheckerSignatures, MissingReturnTypeIsVoid)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {}");

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(item_function(l_Checked, 0));

  EXPECT_TRUE(l_Signature.parameters.empty());
  EXPECT_EQ(l_Signature.return_type, Lode::g_TypeVoid);
}

TEST(CheckerSignatures, SeveralFunctionsAreAllRegistered)
{
  Checked l_Checked;
  check_file(l_Checked, "func a(x: int) {}\n"
                        "func b(x: bool, y: int): bool {}\n"
                        "func c(): int {}\n");

  const Lode::FunctionId l_A = item_function(l_Checked, 0);
  const Lode::FunctionId l_B = item_function(l_Checked, 1);
  const Lode::FunctionId l_C = item_function(l_Checked, 2);

  ASSERT_TRUE(l_A.is_valid());
  ASSERT_TRUE(l_B.is_valid());
  ASSERT_TRUE(l_C.is_valid());
  EXPECT_NE(l_A, l_B);
  EXPECT_NE(l_B, l_C);
  EXPECT_NE(l_A, l_C);

  const Lode::SymbolTable &l_Symbols = l_Checked.result.symbols;

  EXPECT_EQ(l_Checked.names.get_string(l_Symbols.get_function(l_A).name), "a");
  EXPECT_EQ(l_Checked.names.get_string(l_Symbols.get_function(l_B).name), "b");
  EXPECT_EQ(l_Checked.names.get_string(l_Symbols.get_function(l_C).name), "c");

  EXPECT_EQ(l_Symbols.get_function(l_A).parameters.size(), 1u);
  EXPECT_EQ(l_Symbols.get_function(l_B).parameters.size(), 2u);
  EXPECT_EQ(l_Symbols.get_function(l_C).parameters.size(), 0u);

  EXPECT_EQ(l_Symbols.get_function(l_A).return_type, Lode::g_TypeVoid);
  EXPECT_EQ(l_Symbols.get_function(l_B).return_type, Lode::g_TypeBool);
  EXPECT_EQ(l_Symbols.get_function(l_C).return_type, Lode::g_TypeInt);

  EXPECT_EQ(l_Symbols.get_function(l_B).parameters[0], Lode::g_TypeBool);
  EXPECT_EQ(l_Symbols.get_function(l_B).parameters[1], Lode::g_TypeInt);
}

TEST(CheckerSignatures, RegisteredFunctionIsFoundByNameAndArguments)
{
  Checked l_Checked;
  check_file(l_Checked, "func main(): int {}\n"
                        "func add(a: int, b: int): int {}\n");

  const Lode::NameId l_Add = l_Checked.names.insert("add");
  const Lode::FunctionId l_Found = l_Checked.result.symbols.find_function(
      l_Add, {Lode::g_TypeInt, Lode::g_TypeInt});

  EXPECT_TRUE(l_Found.is_valid());
  EXPECT_EQ(l_Found, item_function(l_Checked, 1));
  EXPECT_FALSE(
      l_Checked.result.symbols.find_function(l_Add, {Lode::g_TypeInt})
          .is_valid());
}

TEST(CheckerSignatures, CallsResolveToTheFirstOfTwoDuplicates)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(): int { return 1 }\n"
                        "func f(): int { return 2 }\n"
                        "func main(): int { return f() }");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);
  EXPECT_EQ(l_Checked.diagnostics[0].code, DC::DuplicateFunction);
  EXPECT_EQ(l_Checked.diagnostics[0].line, 2u);

  // the duplicate is registered as well, so its body gets checked
  EXPECT_TRUE(item_function(l_Checked, 1).is_valid());
  EXPECT_NE(item_function(l_Checked, 0), item_function(l_Checked, 1));
  EXPECT_EQ(l_Checked.result
                .node_functions[return_value(l_Checked, 2, 0).index],
            item_function(l_Checked, 0));
}

TEST(CheckerSignatures, DeclarationNodeIsRecorded)
{
  Checked l_Checked;
  check_file(l_Checked, "func f() {}\nfunc g() {}");

  const Lode::SourceFile &l_File =
      l_Checked.ast.get(l_Checked.ast.root).as<Lode::SourceFile>();
  const auto l_Items = l_Checked.ast.get_children(l_File.items);

  EXPECT_EQ(l_Checked.result.symbols
                .get_function(item_function(l_Checked, 0))
                .declaration,
            l_Items[0]);
  EXPECT_EQ(l_Checked.result.symbols
                .get_function(item_function(l_Checked, 1))
                .declaration,
            l_Items[1]);
}

TEST(CheckerSignatures, UnknownParameterTypeIsPlacedOnTheTypeAndBecomesError)
{
  Checked l_Checked;
  check_file(l_Checked, "func g(a: foo) {}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.code, DC::UnknownType);
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::TypeChecker);
  EXPECT_EQ(l_Diagnostic.severity, Lode::Severity::Error);
  EXPECT_EQ(l_Diagnostic.start, 10u);
  EXPECT_EQ(l_Diagnostic.length, 3u);
  EXPECT_EQ(l_Diagnostic.line, 1u);
  EXPECT_EQ(l_Diagnostic.col, 11u);

  // the function is still registered, its parameter is Error
  const Lode::FunctionId l_Id = item_function(l_Checked, 0);
  ASSERT_TRUE(l_Id.is_valid());
  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(l_Id);
  ASSERT_EQ(l_Signature.parameters.size(), 1u);
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeError);
}

TEST(CheckerSignatures, VoidParameterBecomesErrorInTheSignature)
{
  Checked l_Checked;
  check_file(l_Checked, "func g(a: int, b: void) {}");

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(item_function(l_Checked, 0));
  ASSERT_EQ(l_Signature.parameters.size(), 2u);
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeInt);
  EXPECT_EQ(l_Signature.parameters[1], Lode::g_TypeError);
}

TEST(CheckerSignatures, UnknownTypesEverywhereBecomeError)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: foo, b: foo): foo {}");

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(item_function(l_Checked, 0));
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeError);
  EXPECT_EQ(l_Signature.parameters[1], Lode::g_TypeError);
  EXPECT_EQ(l_Signature.return_type, Lode::g_TypeError);
}

TEST(CheckerSignatures, MissingParameterTypeIsOnlyTheParsersError)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a) {}");

  // the parser already complained about the missing type
  EXPECT_FALSE(l_Checked.parse_diagnostics.empty());
  // the checker adds nothing and uses Error for the parameter
  EXPECT_TRUE(l_Checked.diagnostics.empty());

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(item_function(l_Checked, 0));
  ASSERT_EQ(l_Signature.parameters.size(), 1u);
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeError);
}

TEST(CheckerSignatures, MissingBodyDoesNotCrash)
{
  Checked l_Checked;
  check_file(l_Checked, "func f()");

  // the parser reported the missing block, the checker adds nothing
  EXPECT_FALSE(l_Checked.parse_diagnostics.empty());
  EXPECT_TRUE(l_Checked.diagnostics.empty());
  EXPECT_TRUE(item_function(l_Checked, 0).is_valid());
}

TEST(CheckerSignatures, SideTablesCoverEveryNode)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: int): int {}");

  EXPECT_EQ(l_Checked.result.node_types.size(), l_Checked.ast.nodes.size());
  EXPECT_EQ(l_Checked.result.node_symbols.size(),
            l_Checked.ast.nodes.size());
  EXPECT_EQ(l_Checked.result.node_functions.size(),
            l_Checked.ast.nodes.size());

  // the type nodes got their type
  u32 l_IntNodes = 0;
  for (u32 i = 0; i < l_Checked.ast.nodes.size(); ++i) {
    if (l_Checked.ast.nodes[i].kind() == Lode::NodeKind::TypeRef) {
      EXPECT_EQ(l_Checked.result.node_types[i], Lode::g_TypeInt);
      ++l_IntNodes;
    }
  }
  EXPECT_EQ(l_IntNodes, 3u);
}

TEST(CheckerSignatures, SnippetThatIsOneFunction)
{
  Checked l_Checked;
  check_snippet(l_Checked, "func f(a: int): bool { return !a }");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::FunctionId l_Id =
      l_Checked.result.node_functions[l_Checked.ast.root.index];
  ASSERT_TRUE(l_Id.is_valid());

  const Lode::FunctionSignature &l_Signature =
      l_Checked.result.symbols.get_function(l_Id);
  ASSERT_EQ(l_Signature.parameters.size(), 1u);
  EXPECT_EQ(l_Signature.parameters[0], Lode::g_TypeInt);
  EXPECT_EQ(l_Signature.return_type, Lode::g_TypeBool);
}

TEST(CheckerSignatures, SnippetThatIsNotAFunctionRegistersNothing)
{
  Checked l_Checked;
  check_snippet(l_Checked, "val x = 1");

  EXPECT_TRUE(l_Checked.ok);
  EXPECT_TRUE(l_Checked.diagnostics.empty());

  for (const Lode::FunctionId &i_Id : l_Checked.result.node_functions) {
    EXPECT_FALSE(i_Id.is_valid());
  }
}

TEST(CheckerParams, ParametersGetSymbols)
{
  Checked l_Checked;
  check_file(l_Checked, "func add(a: int, b: bool): int { return a }");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::SymbolId l_A =
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index];
  const Lode::SymbolId l_B =
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 1).index];

  ASSERT_TRUE(l_A.is_valid());
  ASSERT_TRUE(l_B.is_valid());
  EXPECT_NE(l_A, l_B);

  const Lode::Symbol &l_SymbolA = l_Checked.result.symbols.get(l_A);
  const Lode::Symbol &l_SymbolB = l_Checked.result.symbols.get(l_B);

  EXPECT_EQ(l_Checked.names.get_string(l_SymbolA.name), "a");
  EXPECT_EQ(l_SymbolA.kind, Lode::SymbolKind::Param);
  EXPECT_EQ(l_SymbolA.type, Lode::g_TypeInt);
  EXPECT_FALSE(l_SymbolA.is_mutable);
  EXPECT_EQ(l_SymbolA.declaration, item_param(l_Checked, 0, 0));

  EXPECT_EQ(l_Checked.names.get_string(l_SymbolB.name), "b");
  EXPECT_EQ(l_SymbolB.kind, Lode::SymbolKind::Param);
  EXPECT_EQ(l_SymbolB.type, Lode::g_TypeBool);
  EXPECT_EQ(l_SymbolB.declaration, item_param(l_Checked, 0, 1));
}

TEST(CheckerParams, SameNameInTwoFunctionsGivesTwoSymbols)
{
  // fails if a function's scope is still open when the next one starts
  Checked l_Checked;
  check_file(l_Checked, "func a(x: int) {}\n"
                        "func b(x: int) {}");

  const Lode::SymbolId l_XA =
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index];
  const Lode::SymbolId l_XB =
      l_Checked.result.node_symbols[item_param(l_Checked, 1, 0).index];

  ASSERT_TRUE(l_XA.is_valid());
  ASSERT_TRUE(l_XB.is_valid());
  EXPECT_NE(l_XA, l_XB);
}

TEST(CheckerParams, DuplicateParameterIsPlacedOnTheSecondOne)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: int, a: int) {}");

  ASSERT_EQ(l_Checked.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Checked.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.code, DC::DuplicateName);
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::TypeChecker);
  EXPECT_EQ(l_Diagnostic.start, 15u);
  EXPECT_EQ(l_Diagnostic.line, 1u);
  EXPECT_EQ(l_Diagnostic.col, 16u);

  // both parameters keep a symbol, so later lookups never meet an invalid id
  EXPECT_TRUE(
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index]
          .is_valid());
  EXPECT_TRUE(
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 1).index]
          .is_valid());
}

TEST(CheckerParams, ParameterWithUnknownTypeStillGetsASymbol)
{
  Checked l_Checked;
  check_file(l_Checked, "func f(a: foo) {}");

  const Lode::SymbolId l_Id =
      l_Checked.result.node_symbols[item_param(l_Checked, 0, 0).index];
  ASSERT_TRUE(l_Id.is_valid());
  EXPECT_EQ(l_Checked.result.symbols.get(l_Id).type, Lode::g_TypeError);
}

TEST(CheckerParams, SnippetFunctionGetsParameterSymbols)
{
  Checked l_Checked;
  check_snippet(l_Checked, "func f(a: int, b: int): int { return a }");

  EXPECT_TRUE(l_Checked.ok);

  const Lode::FuncDecl &l_Decl =
      l_Checked.ast.get(l_Checked.ast.root).as<Lode::FuncDecl>();
  const auto l_Params = l_Checked.ast.get_children(l_Decl.parameters);

  ASSERT_EQ(l_Params.size(), 2u);
  EXPECT_TRUE(l_Checked.result.node_symbols[l_Params[0].index].is_valid());
  EXPECT_TRUE(l_Checked.result.node_symbols[l_Params[1].index].is_valid());
}
