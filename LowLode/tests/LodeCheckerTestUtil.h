#pragma once

#include <gtest/gtest.h>

#include "LodeAst.h"
#include "LodeChecker.h"
#include "LodeDiagnostics.h"
#include "LodeLexer.h"
#include "LodeParser.h"
#include "LowUtilContainers.h"

using DC = Lode::DiagnosticsCode;

// Everything one run produces. Lives as long as the test, so the
// checker's StringView stays valid.
struct Checked
{
  Low::Util::String code;
  // Fill before checking to give the script native functions
  Lode::Environment environment;
  Lode::NameTable names;
  Lode::Ast ast;
  Low::Util::List<Lode::Diagnostic> parse_diagnostics;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::CheckResult result;
  bool ok = false;
};

inline void check_file(Checked &p_Checked,
                       const Low::Util::String &p_Code)
{
  p_Checked.code = p_Code;

  Low::Util::List<Lode::Token> l_TokenStream;
  Lode::tokenize(p_Checked.code, l_TokenStream,
                 p_Checked.parse_diagnostics);
  Lode::parse(p_Checked.code, l_TokenStream, p_Checked.names,
              p_Checked.ast, p_Checked.parse_diagnostics);

  p_Checked.ok = Lode::check(p_Checked.environment, p_Checked.code,
                             p_Checked.ast, p_Checked.names,
                             p_Checked.diagnostics, p_Checked.result);
}

inline void check_snippet(Checked &p_Checked,
                          const Low::Util::String &p_Code)
{
  p_Checked.code = p_Code;

  Low::Util::List<Lode::Token> l_TokenStream;
  Lode::tokenize(p_Checked.code, l_TokenStream,
                 p_Checked.parse_diagnostics);
  Lode::parse_snippet(p_Checked.code, l_TokenStream, p_Checked.names,
                      p_Checked.ast, p_Checked.parse_diagnostics);

  p_Checked.ok = Lode::check(p_Checked.environment, p_Checked.code,
                             p_Checked.ast, p_Checked.names,
                             p_Checked.diagnostics, p_Checked.result);
}

// The function registered for the n-th top-level item of a parsed
// file
inline Lode::FunctionId item_function(const Checked &p_Checked,
                                      const u32 p_Index)
{
  const Lode::SourceFile &l_File =
      p_Checked.ast.get(p_Checked.ast.root).as<Lode::SourceFile>();
  const auto l_Items = p_Checked.ast.get_children(l_File.items);

  return p_Checked.result.node_functions[l_Items[p_Index].index];
}

// The n-th parameter node of the n-th top-level function
inline Lode::NodeId item_param(const Checked &p_Checked,
                               const u32 p_Item, const u32 p_Param)
{
  const Lode::SourceFile &l_File =
      p_Checked.ast.get(p_Checked.ast.root).as<Lode::SourceFile>();
  const auto l_Items = p_Checked.ast.get_children(l_File.items);
  const Lode::FuncDecl &l_Decl =
      p_Checked.ast.get(l_Items[p_Item]).as<Lode::FuncDecl>();

  return p_Checked.ast.get_children(l_Decl.parameters)[p_Param];
}

// The n-th statement in the body of the n-th top-level function
inline Lode::NodeId body_statement(const Checked &p_Checked,
                                   const u32 p_Item, const u32 p_Stmt)
{
  const Lode::SourceFile &l_File =
      p_Checked.ast.get(p_Checked.ast.root).as<Lode::SourceFile>();
  const auto l_Items = p_Checked.ast.get_children(l_File.items);
  const Lode::FuncDecl &l_Decl =
      p_Checked.ast.get(l_Items[p_Item]).as<Lode::FuncDecl>();
  const Lode::StmtBlock &l_Block =
      p_Checked.ast.get(l_Decl.body).as<Lode::StmtBlock>();

  return p_Checked.ast.get_children(l_Block.statements)[p_Stmt];
}

// The value expression of the n-th statement, which has to be a
// return
inline Lode::NodeId return_value(const Checked &p_Checked,
                                 const u32 p_Item, const u32 p_Stmt)
{
  return p_Checked.ast.get(body_statement(p_Checked, p_Item, p_Stmt))
      .as<Lode::ReturnStmt>()
      .value;
}

// The symbol of the n-th statement of the n-th function, which has to
// be a val or var
inline Lode::SymbolId local_symbol(const Checked &p_Checked,
                                   const u32 p_Item, const u32 p_Stmt)
{
  return p_Checked.result
      .node_symbols[body_statement(p_Checked, p_Item, p_Stmt).index];
}

// "func f(<params>): <ret> { return <expr> }"
inline Low::Util::String func_returning(const char *p_Params,
                                        const char *p_Return,
                                        const char *p_Expr)
{
  return Low::Util::String("func f(") + p_Params + "): " + p_Return +
         " { return " + p_Expr + " }";
}

struct ExpectedDiagnostic
{
  Lode::DiagnosticsCode code;
  u32 line;
};

// One row of a table: a source and every diagnostic it must produce,
// in order. No rows means clean.
struct DiagnosticCase
{
  Low::Util::String source;
  Low::Util::List<ExpectedDiagnostic> expected;
};

inline void expect_diagnostics(const DiagnosticCase &p_Case)
{
  SCOPED_TRACE(p_Case.source.c_str());

  Checked l_Checked;
  check_file(l_Checked, p_Case.source);

  EXPECT_EQ(l_Checked.ok, p_Case.expected.empty());
  ASSERT_EQ(l_Checked.diagnostics.size(), p_Case.expected.size());

  for (u32 i = 0; i < p_Case.expected.size(); ++i) {
    EXPECT_EQ(l_Checked.diagnostics[i].code, p_Case.expected[i].code)
        << "diagnostic " << i;
    EXPECT_EQ(l_Checked.diagnostics[i].line, p_Case.expected[i].line)
        << "diagnostic " << i;
  }
}
