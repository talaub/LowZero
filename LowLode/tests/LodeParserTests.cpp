#include <gtest/gtest.h>

#include "LodeAst.h"
#include "LodeDiagnostics.h"
#include "LodeLexer.h"
#include "LodeOpCodes.h"
#include "LodeParser.h"
#include "LowUtilString.h"
#include "LowUtilContainers.h"

// Prints a tree as one line, e.g. 1+2*3 -> (+ 1 (* 2 3))
static void print_node(const Lode::Ast &p_Ast,
                       const Lode::NameTable &p_NameTable,
                       const Lode::NodeId p_Id,
                       Low::Util::String &p_Out)
{
  if (!p_Id.is_valid()) {
    p_Out.append("<none>");
    return;
  }

  const Lode::Node &l_Node = p_Ast.get(p_Id);

  switch (l_Node.kind()) {
  case Lode::NodeKind::TypeRef: {
    const Lode::TypeRef &detail = l_Node.as<Lode::TypeRef>();

    const Low::Util::StringView name =
        p_NameTable.get_string(detail.name.id);

    p_Out.append(name.data(), name.size());
    break;
  }
  case Lode::NodeKind::VarDecl: {
    const Lode::VarDecl &detail = l_Node.as<Lode::VarDecl>();
    p_Out.append("(");
    if (detail.kind == Lode::VarKind::Val) {
      p_Out.append("val");
    } else if (detail.kind == Lode::VarKind::Var) {
      p_Out.append("var");
    } else if (detail.kind == Lode::VarKind::Const) {
      p_Out.append("const");
    }
    p_Out.append(" ");

    if (detail.name.id.is_valid()) {
      const Low::Util::StringView name =
          p_NameTable.get_string(detail.name.id);
      p_Out.append(name.data(), name.size());
    } else {
      p_Out.append("<noname>");
    }
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, detail.type, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, detail.initializer, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::SourceFile: {
    const Lode::SourceFile &l_File = l_Node.as<Lode::SourceFile>();
    p_Out.append("(file");
    for (const Lode::NodeId i_Item : p_Ast.get_children(l_File.items)) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, i_Item, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::FuncParamDecl: {
    const Lode::FuncParamDecl &l_Param =
        l_Node.as<Lode::FuncParamDecl>();
    p_Out.append("(");
    if (l_Param.name.id.is_valid()) {
      const Low::Util::StringView l_Name =
          p_NameTable.get_string(l_Param.name.id);
      p_Out.append(l_Name.data(), l_Name.size());
    } else {
      p_Out.append("<noname>");
    }
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Param.type, p_Out);
    if (l_Param.default_value.is_valid()) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, l_Param.default_value, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::FuncDecl: {
    const Lode::FuncDecl &l_Func = l_Node.as<Lode::FuncDecl>();
    p_Out.append("(func ");
    if (l_Func.name.id.is_valid()) {
      const Low::Util::StringView l_Name =
          p_NameTable.get_string(l_Func.name.id);
      p_Out.append(l_Name.data(), l_Name.size());
    } else {
      p_Out.append("<noname>");
    }
    p_Out.append(" (");
    bool l_First = true;
    for (const Lode::NodeId i_Param :
         p_Ast.get_children(l_Func.parameters)) {
      if (!l_First) {
        p_Out.append(" ");
      }
      l_First = false;
      print_node(p_Ast, p_NameTable, i_Param, p_Out);
    }
    p_Out.append(") ");
    print_node(p_Ast, p_NameTable, l_Func.return_type, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Func.body, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::ReturnStmt: {
    const Lode::ReturnStmt &l_Stmt = l_Node.as<Lode::ReturnStmt>();
    p_Out.append("(return");
    if (l_Stmt.value.is_valid()) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, l_Stmt.value, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::StmtBlock: {
    const Lode::StmtBlock &l_Block = l_Node.as<Lode::StmtBlock>();
    p_Out.append("(block");
    for (const Lode::NodeId i_Child :
         p_Ast.get_children(l_Block.statements)) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, i_Child, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::CallExpr: {
    const Lode::CallExpr &l_Expr = l_Node.as<Lode::CallExpr>();
    p_Out.append("(call ");
    print_node(p_Ast, p_NameTable, l_Expr.callee, p_Out);
    for (const Lode::NodeId i_Child :
         p_Ast.get_children(l_Expr.arguments)) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, i_Child, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::IntLiteralExpr: {
    p_Out.append(
        std::to_string(l_Node.as<Lode::IntLiteralExpr>().value)
            .c_str());
    break;
  }
  case Lode::NodeKind::IdentifierExpr: {
    const Low::Util::StringView l_Name = p_NameTable.get_string(
        l_Node.as<Lode::IdentifierExpr>().name.id);
    p_Out.append(l_Name.data(), l_Name.size());
    break;
  }
  case Lode::NodeKind::MemberExpr: {
    const Lode::MemberExpr &l_Expr = l_Node.as<Lode::MemberExpr>();
    p_Out.append("(. ");
    print_node(p_Ast, p_NameTable, l_Expr.object, p_Out);
    p_Out.append(" ");
    const Low::Util::StringView l_Name =
        p_NameTable.get_string(l_Expr.name.id);
    p_Out.append(l_Name.data(), l_Name.size());
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::UnaryExpr: {
    const Lode::UnaryExpr &l_Expr = l_Node.as<Lode::UnaryExpr>();
    p_Out.append("(");
    p_Out.append(l_Expr.op == Lode::UnaryOp::Neg ? "neg" : "not");
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.operand, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::BinaryExpr: {
    const Lode::BinaryExpr &l_Expr = l_Node.as<Lode::BinaryExpr>();

    const char *l_Op = "?";
    switch (l_Expr.op) {
    case Lode::BinaryOp::Add:
      l_Op = "+";
      break;
    case Lode::BinaryOp::Sub:
      l_Op = "-";
      break;
    case Lode::BinaryOp::Mul:
      l_Op = "*";
      break;
    case Lode::BinaryOp::Div:
      l_Op = "/";
      break;
    case Lode::BinaryOp::Equals:
      l_Op = "==";
      break;
    case Lode::BinaryOp::NotEquals:
      l_Op = "!=";
      break;
    case Lode::BinaryOp::Less:
      l_Op = "<";
      break;
    case Lode::BinaryOp::LessEqual:
      l_Op = "<=";
      break;
    case Lode::BinaryOp::Greater:
      l_Op = ">";
      break;
    case Lode::BinaryOp::GreaterEqual:
      l_Op = ">=";
      break;
    case Lode::BinaryOp::BoolAnd:
      l_Op = "&&";
      break;
    case Lode::BinaryOp::BoolOr:
      l_Op = "||";
      break;
    }

    p_Out.append("(");
    p_Out.append(l_Op);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.lhs, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.rhs, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::IfExpr: {
    const Lode::IfExpr &l_Expr = l_Node.as<Lode::IfExpr>();
    p_Out.append("(if ");
    print_node(p_Ast, p_NameTable, l_Expr.condition, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.block, p_Out);
    if (l_Expr.else_block.is_valid()) {
      p_Out.append(" ");
      print_node(p_Ast, p_NameTable, l_Expr.else_block, p_Out);
    }
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::WhileStmt: {
    const Lode::WhileStmt &l_Stmt = l_Node.as<Lode::WhileStmt>();
    p_Out.append("(while ");
    print_node(p_Ast, p_NameTable, l_Stmt.condition, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Stmt.block, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::BoolLiteralExpr: {
    p_Out.append(l_Node.as<Lode::BoolLiteralExpr>().value ? "true"
                                                          : "false");
    break;
  }
  case Lode::NodeKind::ErrorNode: {
    p_Out.append("<error>");
    break;
  }
  case Lode::NodeKind::AssignExpr: {
    const Lode::AssignExpr &l_Expr = l_Node.as<Lode::AssignExpr>();
    const char *l_Ops[] = {"=", "+=", "-=", "*=", "/="};
    p_Out.append("(");
    p_Out.append(l_Ops[static_cast<u32>(l_Expr.op)]);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.target, p_Out);
    p_Out.append(" ");
    print_node(p_Ast, p_NameTable, l_Expr.value, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::IncExpr: {
    const Lode::IncExpr &l_Expr = l_Node.as<Lode::IncExpr>();
    p_Out.append(l_Expr.prefix ? "(pre" : "(post");
    p_Out.append(l_Expr.dec ? "-- " : "++ ");
    print_node(p_Ast, p_NameTable, l_Expr.operand, p_Out);
    p_Out.append(")");
    break;
  }
  case Lode::NodeKind::BreakStmt: {
    p_Out.append("(break)");
    break;
  }
  case Lode::NodeKind::ContinueStmt: {
    p_Out.append("(continue)");
    break;
  }
  default: {
    p_Out.append("<unprinted>");
    break;
  }
  }
}

static Low::Util::String
parse_to_string(const Low::Util::String &p_Code)
{
  Lode::Ast l_Ast;
  Low::Util::List<Lode::Diagnostic> l_Diagnostics;
  Lode::NameTable l_NameTable;
  Low::Util::List<Lode::Token> l_TokenStream;

  Lode::tokenize(p_Code, l_TokenStream, l_Diagnostics);
  Lode::parse_snippet(p_Code, l_TokenStream, l_NameTable, l_Ast,
                      l_Diagnostics);

  Low::Util::String l_Result;
  print_node(l_Ast, l_NameTable, l_Ast.root, l_Result);

  return l_Result;
}

struct TreeCase
{
  const char *code;
  const char *tree;
};

TEST(Parser, Trees)
{
  const TreeCase l_Cases[] = {
      // atoms
      {"5", "5"},
      {"x", "x"},
      {"true", "true"},
      {"false", "false"},
      // the parser does not care about types: that is the checker's job
      {"!true", "(not true)"},
      {"true+1", "(+ true 1)"},
      {"-false", "(neg false)"},
      {"f(true, 1)", "(call f true 1)"},
      {"(false)", "false"},

      // precedence and grouping
      {"1+2", "(+ 1 2)"},
      {"1+2*3", "(+ 1 (* 2 3))"},
      {"1*2+3", "(+ (* 1 2) 3)"},
      {"1-2-3", "(- (- 1 2) 3)"},
      {"8/4/2", "(/ (/ 8 4) 2)"},

      // every comparison and equality operator
      {"a<b", "(< a b)"},
      {"a<=b", "(<= a b)"},
      {"a>b", "(> a b)"},
      {"a>=b", "(>= a b)"},
      {"a==b", "(== a b)"},
      {"a!=b", "(!= a b)"},

      // arithmetic binds tighter than comparison, comparison tighter than equality
      {"1+2<3", "(< (+ 1 2) 3)"},
      {"1<2+3", "(< 1 (+ 2 3))"},
      {"1+2==3", "(== (+ 1 2) 3)"},
      {"1==2+3", "(== 1 (+ 2 3))"},
      {"1*2>=3*4", "(>= (* 1 2) (* 3 4))"},
      {"a<b==c<d", "(== (< a b) (< c d))"},
      {"a==b<c", "(== a (< b c))"},
      {"a!=b>=c", "(!= a (>= b c))"},

      // prefix binds tighter than any of them
      {"-a<b", "(< (neg a) b)"},
      {"!a==b", "(== (not a) b)"},
      {"-a*b<c", "(< (* (neg a) b) c)"},

      // they chain to the left like + and -, whether or not they type-check
      {"a<b<c", "(< (< a b) c)"},
      {"a==b==c", "(== (== a b) c)"},
      {"a<b>c", "(> (< a b) c)"},
      {"a!=b==c", "(== (!= a b) c)"},

      // parentheses override
      {"a<(b<c)", "(< a (< b c))"},
      {"(a==b)==c", "(== (== a b) c)"},
      {"(1+2)*3==9", "(== (* (+ 1 2) 3) 9)"},

      // calls and literals
      {"f(1)<g(2)", "(< (call f 1) (call g 2))"},
      {"true==false", "(== true false)"},

      // missing sides still give a tree
      {"a<", "(< a <error>)"},
      {"<", "<error>"},

      // prefix
      {"-x", "(neg x)"},
      {"!x", "(not x)"},
      {"-1+2", "(+ (neg 1) 2)"},
      {"-1*2", "(* (neg 1) 2)"},

      // parentheses
      {"(1+2)*3", "(* (+ 1 2) 3)"},
      {"2*(1+2)", "(* 2 (+ 1 2))"},
      {"-(1+2)", "(neg (+ 1 2))"},
      {"-(1+2)*3", "(* (neg (+ 1 2)) 3)"},
      {"((1))", "1"},

      // broken input still gives a tree
      {"", "<error>"},
      {"+", "<error>"},
      {"1+", "(+ 1 <error>)"},
      {"(1+2", "(+ 1 2)"},
      {"()", "<error>"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, IntLiteral)
{
  {
    Lode::Ast ast;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::NameTable nameTable;

    const Low::Util::String code = "5";
    Low::Util::List<Lode::Token> tokenStream;

    Lode::tokenize(code, tokenStream, diagnostics);

    Lode::parse_snippet(code, tokenStream, nameTable, ast,
                        diagnostics);

    EXPECT_TRUE(ast.root.is_valid());
    EXPECT_EQ(ast.nodes.size(), 1);

    EXPECT_EQ(ast.get(ast.root).kind(),
              Lode::NodeKind::IntLiteralExpr);
    EXPECT_EQ(ast.get(ast.root).as<Lode::IntLiteralExpr>().value, 5);
  }
}

TEST(Parser, Empty)
{
  {
    Lode::Ast ast;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::NameTable nameTable;

    const Low::Util::String code = "";
    Low::Util::List<Lode::Token> tokenStream;

    Lode::tokenize(code, tokenStream, diagnostics);

    Lode::parse_snippet(code, tokenStream, nameTable, ast,
                        diagnostics);

    EXPECT_TRUE(ast.root.is_valid());
    EXPECT_EQ(ast.nodes.size(), 1);
    EXPECT_EQ(ast.get(ast.root).kind(), Lode::NodeKind::ErrorNode);
  }
}

TEST(Parser, FailIntParse)
{
  {
    Lode::Ast ast;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::NameTable nameTable;

    const Low::Util::String code = "+";
    Low::Util::List<Lode::Token> tokenStream;

    Lode::tokenize(code, tokenStream, diagnostics);

    Lode::parse_snippet(code, tokenStream, nameTable, ast,
                        diagnostics);

    EXPECT_TRUE(ast.root.is_valid());
    EXPECT_EQ(ast.nodes.size(), 1);
    EXPECT_EQ(ast.get(ast.root).kind(), Lode::NodeKind::ErrorNode);

    EXPECT_EQ(diagnostics.size(), 1);
    EXPECT_EQ(diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, IdentifierExpr)
{
  {
    Lode::Ast ast;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::NameTable nameTable;

    const Low::Util::String code = "test";
    Low::Util::List<Lode::Token> tokenStream;

    Lode::tokenize(code, tokenStream, diagnostics);

    Lode::parse_snippet(code, tokenStream, nameTable, ast,
                        diagnostics);

    EXPECT_TRUE(ast.root.is_valid());
    EXPECT_EQ(ast.nodes.size(), 1);

    EXPECT_EQ(ast.get(ast.root).kind(),
              Lode::NodeKind::IdentifierExpr);
    EXPECT_EQ(
        nameTable.get_string(
            ast.get(ast.root).as<Lode::IdentifierExpr>().name.id),
        "test");
  }
}

TEST(Parser, IntAddition)
{
  {
    Lode::Ast ast;
    Low::Util::List<Lode::Diagnostic> diagnostics;
    Lode::NameTable nameTable;

    const Low::Util::String code = "5 + 3";
    Low::Util::List<Lode::Token> tokenStream;

    Lode::tokenize(code, tokenStream, diagnostics);

    Lode::parse_snippet(code, tokenStream, nameTable, ast,
                        diagnostics);

    EXPECT_TRUE(ast.root.is_valid());
    EXPECT_EQ(ast.nodes.size(), 3);

    EXPECT_EQ(ast.get(ast.root).kind(), Lode::NodeKind::BinaryExpr);
    EXPECT_EQ(ast.get(ast.root).as<Lode::BinaryExpr>().op,
              Lode::BinaryOp::Add);
  }
}

TEST(Parser, Calls)
{
  const TreeCase l_Cases[] = {
      {"f()", "(call f)"},
      {"f ()", "(call f)"},
      {"f()+1", "(+ (call f) 1)"},
      {"-f()", "(neg (call f))"},
      {"1+f()*2", "(+ 1 (* (call f) 2))"},
      {"f()()", "(call (call f))"},

  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, CallArgs)
{
  const TreeCase l_Cases[] = {
      {"f(1)", "(call f 1)"},
      {"f(1,2)", "(call f 1 2)"},
      {"f(1,)", "(call f 1)"},
      {"f(1+2*3,-x)", "(call f (+ 1 (* 2 3)) (neg x))"},
      {"f(1,g(2,3))", "(call f 1 (call g 2 3))"},
      {"f(g(1,2), 3)", "(call f (call g 1 2) 3)"},
      {"f(g(h(1)))", "(call f (call g (call h 1)))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, OperatorNewlines)
{
  const TreeCase l_Cases[] = {{"1\n+2", "1"},
                              {"1+\n2", "(+ 1 2)"},
                              {"1\n-2", "1"},
                              {"1+2\n*3", "(+ 1 2)"},
                              {"f\n()", "f"},
                              {"(1+\n2)*3", "(* (+ 1 2) 3)"},
                              {"(1\n+2)", "(+ 1 2)"},
                              {"f(\n1\n+2)", "(call f (+ 1 2))"},
                              {"f(\n1,\n-2\n)", "(call f 1 (neg 2))"},
                              {"(f\n(1))", "(call f 1)"},
                              {"(1)\n+2", "1"}};

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

static Low::Util::List<Lode::Diagnostic>
parse_diagnostics(const Low::Util::String &p_Code)
{
  Lode::Ast l_Ast;
  Low::Util::List<Lode::Diagnostic> l_Diagnostics;
  Lode::NameTable l_NameTable;
  Low::Util::List<Lode::Token> l_TokenStream;

  Lode::tokenize(p_Code, l_TokenStream, l_Diagnostics);
  Lode::parse_snippet(p_Code, l_TokenStream, l_NameTable, l_Ast,
                      l_Diagnostics);

  return l_Diagnostics;
}

TEST(Parser, VarDeclDiagnostics)
{
  {
    const auto l_Diagnostics = parse_diagnostics("val x = 5");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("val = 5");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedName);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("val x: = 5");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedType);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("val x =");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, Return)
{
  const TreeCase l_Cases[] = {
      {"return 5", "(return 5)"},
      {"return", "(return)"},
      {"return;", "(return)"},
      {"return 5;", "(return 5)"},
      {"return 1+2*3", "(return (+ 1 (* 2 3)))"},
      {"return f(1)", "(return (call f 1))"},
      {"return -x", "(return (neg x))"},
      {"return (1+\n2)", "(return (+ 1 2))"},

      // the value must start on the same line
      {"return\n5", "(return)"},
      {"return\n-5", "(return)"},

      // broken input still gives a return
      {"return +", "(return <error>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, ReturnDiagnostics)
{
  {
    const auto l_Diagnostics = parse_diagnostics("return 5");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("return");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("return +");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, ReturnRange)
{
  const char *l_Codes[] = {"return 5", "return", "return 5;"};
  const u32 l_Lengths[] = {8, 6, 9};

  for (u32 i = 0; i < 3; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, VarDeclRange)
{
  const char *l_Codes[] = {"val x = 5", "val x = 5;"};
  const u32 l_Lengths[] = {9, 10};

  for (u32 i = 0; i < 2; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, VarDecl)
{
  const TreeCase l_Cases[] = {
      {"val x = 5", "(val x <none> 5)"},
      {"var hp: int = 5", "(var hp int 5)"},
      {"var hp: int", "(var hp int <none>)"},
      {"val s = 1+2*3", "(val s <none> (+ 1 (* 2 3)))"},
      {"val r = f(1,2)", "(val r <none> (call f 1 2))"},
      {"val x = 5;", "(val x <none> 5)"},
      {"val x: int = f(1)", "(val x int (call f 1))"},
      {"val x = -y", "(val x <none> (neg y))"},

      // newlines
      {"val x =\n5", "(val x <none> 5)"},
      {"val x: int =\n5", "(val x int 5)"},
      {"val x = 1\n+2", "(val x <none> 1)"},
      {"val x = 1 +\n2", "(val x <none> (+ 1 2))"},
      {"val x = f(\n1,\n2\n)", "(val x <none> (call f 1 2))"},
      {"val x\n= 5", "(val x <none> <none>)"},
      {"var hp\n: int", "(var hp <none> <none>)"},

      // broken input still gives a declaration
      {"val = 5", "(val <noname> <none> 5)"},
      {"val x: = 5", "(val x <error> 5)"},
      {"val x =", "(val x <none> <error>)"},
      {"val", "(val <noname> <none> <none>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, Block)
{
  const TreeCase l_Cases[] = {
      {"{}", "(block)"},
      {"{ return 5 }", "(block (return 5))"},
      {"{ val x = 1\n return x }",
       "(block (val x <none> 1) (return x))"},
      {"{ val x = 1; val y = 2 }",
       "(block (val x <none> 1) (val y <none> 2))"},
      {"{ f(1)\n g(2) }", "(block (call f 1) (call g 2))"},
      {"{ ;; }", "(block)"},
      {"{ val x = 1;; return x }",
       "(block (val x <none> 1) (return x))"},

      // a line starting with an operator is a new statement
      {"{ val x = 1\n -x }", "(block (val x <none> 1) (neg x))"},
      {"{\n val x = 1 +\n 2\n return x\n}",
       "(block (val x <none> (+ 1 2)) (return x))"},

      // broken input still gives a block
      {"{ return 5", "(block (return 5))"},
      {"{ ) }", "(block <error>)"},
      {"{ ) ) }", "(block <error> <error>)"},
      {"{ val = 1 return 2 }",
       "(block (val <noname> <none> 1) (return 2))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, BlockDiagnostics)
{
  {
    const auto l_Diagnostics = parse_diagnostics("{ return 5 }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("{ ;; }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("{ return 5");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::UnexpectedToken);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("{ ) }");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, FuncDecl)
{
  const TreeCase l_Cases[] = {
      {"func f() {}", "(func f () <none> (block))"},
      {"func f(): int { return 1 }",
       "(func f () int (block (return 1)))"},
      {"func add(a: int, b: int): int { return a + b }",
       "(func add ((a int) (b int)) int (block (return (+ a b))))"},
      {"func f(a: int,) {}", "(func f ((a int)) <none> (block))"},
      {"func f(a: int = 1) {}",
       "(func f ((a int 1)) <none> (block))"},
      {"func f(a: int, b: int = 1 + 2) {}",
       "(func f ((a int) (b int (+ 1 2))) <none> (block))"},
      {"func f(a: int): int {\n val b = a * 2\n return b\n}",
       "(func f ((a int)) int (block (val b <none> (* a 2)) (return "
       "b)))"},

      // newlines
      {"func f(\n a: int,\n b: int\n): int {}",
       "(func f ((a int) (b int)) int (block))"},
      {"func f()\n{}", "(func f () <none> (block))"},

      // broken input still gives a function
      {"func () {}", "(func <noname> () <none> (block))"},
      {"func f(: int) {}",
       "(func f ((<noname> int)) <none> (block))"},
      {"func f(a) {}", "(func f ((a <error>)) <none> (block))"},
      {"func f(a: ) {}", "(func f ((a <error>)) <none> (block))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

// A function needs a block body: no block gives one error and no body
// node
TEST(Parser, FuncDeclMissingBody)
{
  const TreeCase l_Cases[] = {
      {"func f()", "(func f () <none> <none>)"},
      {"func f(a: int): int", "(func f ((a int)) int <none>)"},
      {"func f() return 1", "(func f () <none> <none>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }

  const auto l_Diagnostics = parse_diagnostics("func f()");
  EXPECT_EQ(l_Diagnostics.size(), 1);
}

// Junk in the parameter list must never loop forever
TEST(Parser, FuncDeclTerminates)
{
  const char *l_Codes[] = {"func f(1) {}",
                           "func f(+) {}",
                           "func f(a b: int) {}",
                           "func f(,) {}",
                           "func f(a: int b: int) {}",
                           "func f(a: int",
                           "func f(",
                           "func"};

  for (const char *i_Code : l_Codes) {
    SCOPED_TRACE(i_Code);
    const auto l_Diagnostics = parse_diagnostics(i_Code);
    EXPECT_FALSE(l_Diagnostics.empty());
  }
}

TEST(Parser, FuncDeclDiagnostics)
{
  {
    const auto l_Diagnostics = parse_diagnostics(
        "func add(a: int, b: int): int { return a + b }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("func () {}");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedName);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("func f(a) {}");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedType);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("func f(a: ) {}");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedType);
  }
}

TEST(Parser, FuncDeclRange)
{
  const char *l_Codes[] = {"func f() {}",
                           "func f(): int { return 1 }",
                           "func f(a: int,) {}"};
  const u32 l_Lengths[] = {11, 26, 18};

  for (u32 i = 0; i < 3; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

// The same helpers for whole files, which go through Lode::parse
static Low::Util::String file_to_string(const Low::Util::String &p_Code)
{
  Lode::Ast l_Ast;
  Low::Util::List<Lode::Diagnostic> l_Diagnostics;
  Lode::NameTable l_NameTable;
  Low::Util::List<Lode::Token> l_TokenStream;

  Lode::tokenize(p_Code, l_TokenStream, l_Diagnostics);
  Lode::parse(p_Code, l_TokenStream, l_NameTable, l_Ast, l_Diagnostics);

  Low::Util::String l_Result;
  print_node(l_Ast, l_NameTable, l_Ast.root, l_Result);

  return l_Result;
}

static Low::Util::List<Lode::Diagnostic>
file_diagnostics(const Low::Util::String &p_Code)
{
  Lode::Ast l_Ast;
  Low::Util::List<Lode::Diagnostic> l_Diagnostics;
  Lode::NameTable l_NameTable;
  Low::Util::List<Lode::Token> l_TokenStream;

  Lode::tokenize(p_Code, l_TokenStream, l_Diagnostics);
  Lode::parse(p_Code, l_TokenStream, l_NameTable, l_Ast, l_Diagnostics);

  return l_Diagnostics;
}

TEST(Parser, FileTrees)
{
  const TreeCase l_Cases[] = {
      {"", "(file)"},
      {"  \n\n", "(file)"},
      {"func f() {}", "(file (func f () <none> (block)))"},
      {"func a() {}\nfunc b(): int { return 1 }",
       "(file (func a () <none> (block)) (func b () int (block (return "
       "1))))"},
      {"// one\n\nfunc a() {}\n/* two */\nfunc b() {}\n",
       "(file (func a () <none> (block)) (func b () <none> (block)))"},
      {"func a() {};\n;func b() {}",
       "(file (func a () <none> (block)) (func b () <none> (block)))"},

      // the parser accepts a top-level val, the type checker rejects it
      {"val x = 1\nfunc f() {}",
       "(file (val x <none> 1) (func f () <none> (block)))"},

      // junk is skipped up to the next declaration
      {"foo func f() {}", "(file (func f () <none> (block)))"},
      {"foo bar baz func f() {}", "(file (func f () <none> (block)))"},
      {"func f() {} }", "(file (func f () <none> (block)))"},
      {"return 1\nfunc f() {}", "(file (func f () <none> (block)))"},
      {"1 + 2", "(file)"},
      {"foo func f() {} bar", "(file (func f () <none> (block)))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(file_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, FileDiagnostics)
{
  {
    const auto l_Diagnostics = file_diagnostics("");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = file_diagnostics(";;;");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics =
        file_diagnostics("func a() {}\nfunc b(): int { return 1 }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }

  // one message for a whole run of junk
  const char *l_OneError[] = {"foo",
                              "foo bar baz",
                              "1 + 2",
                              "func f() {} }",
                              "return 1\nfunc f() {}",
                              "foo func f() {}"};
  for (const char *i_Code : l_OneError) {
    SCOPED_TRACE(i_Code);
    const auto l_Diagnostics = file_diagnostics(i_Code);
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedDeclaration);
  }

  // two separate runs of junk are two messages
  {
    const auto l_Diagnostics = file_diagnostics("foo func f() {} bar");
    EXPECT_EQ(l_Diagnostics.size(), 2);
  }
}

// A broken function must not swallow the functions after it
TEST(Parser, FileRecovery)
{
  const TreeCase l_Cases[] = {
      {"func f() { ) }\nfunc g() {}",
       "(file (func f () <none> (block <error>)) (func g () <none> "
       "(block)))"},
      {"func f() { return 1\nfunc g() {}",
       "(file (func f () <none> (block (return 1))) (func g () <none> "
       "(block)))"},
      {"func f()\nfunc g() {}",
       "(file (func f () <none> <none>) (func g () <none> (block)))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(file_to_string(i_Case.code).c_str(), i_Case.tree);
  }

  // the missing } is the only error
  {
    const auto l_Diagnostics =
        file_diagnostics("func f() { return 1\nfunc g() {}");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::UnexpectedToken);
  }
}

// Junk must never loop forever
TEST(Parser, FileTerminates)
{
  const char *l_Codes[] = {"foo bar baz", "}}}",    ")))",
                           "func",        "func func func", "val",
                           "1 2 3",       "func f(", "func f() {",
                           "{",           "func f() { { { }"};

  for (const char *i_Code : l_Codes) {
    SCOPED_TRACE(i_Code);
    const auto l_Diagnostics = file_diagnostics(i_Code);
    EXPECT_FALSE(l_Diagnostics.empty());
  }
}

TEST(Parser, FileRange)
{
  const char *l_Codes[] = {"", "func f() {}", "\n\nfunc f() {}\n"};
  const u32 l_Lengths[] = {0, 11, 14};

  for (u32 i = 0; i < 3; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse(l_Code, l_TokenStream, l_NameTable, l_Ast,
                l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, If)
{
  const TreeCase l_Cases[] = {
      // bodies are blocks or single statements, else is optional
      {"if (a) b", "(if a b)"},
      {"if (a) b else c", "(if a b c)"},
      {"if (a) { b }", "(if a (block b))"},
      {"if (a) { b } else { c }", "(if a (block b) (block c))"},
      {"if (a) {}", "(if a (block))"},
      {"if (a) {} else {}", "(if a (block) (block))"},
      {"if (a) { b } else c", "(if a (block b) c)"},
      {"if (a) b else { c }", "(if a b (block c))"},
      {"if (a) return 1 else return 2", "(if a (return 1) (return 2))"},
      {"if (a) { return 1 }", "(if a (block (return 1)))"},

      // the condition is any expression
      {"if (a < b) c", "(if (< a b) c)"},
      {"if (f(1)) c", "(if (call f 1) c)"},
      {"if (!a) c", "(if (not a) c)"},
      {"if (true) c", "(if true c)"},
      {"if ((a)) c", "(if a c)"},

      // else if is an else whose body is an if
      {"if (a) b else if (c) d", "(if a b (if c d))"},
      {"if (a) b else if (c) d else e", "(if a b (if c d e))"},
      {"if (a) {} else if (b) {} else {}",
       "(if a (block) (if b (block) (block)))"},

      // an else belongs to the nearest if
      {"if (a) if (b) c else d", "(if a (if b c d))"},
      {"if (a) { if (b) c } else d", "(if a (block (if b c)) d)"},

      // semicolons and newlines before else
      {"if (a) b; else c", "(if a b c)"},
      {"if (a) b\nelse c", "(if a b c)"},
      {"if (a) { b }\nelse { c }", "(if a (block b) (block c))"},

      // an if is an expression
      {"val x = if (a) 1 else 2", "(val x <none> (if a 1 2))"},
      {"val x = if (a) { 1 } else { 2 }",
       "(val x <none> (if a (block 1) (block 2)))"},
      {"1 + if (a) 2 else 3", "(+ 1 (if a 2 3))"},
      {"f(if (a) 1 else 2)", "(call f (if a 1 2))"},
      {"return if (a) 1 else 2", "(return (if a 1 2))"},
      // the else body is a whole statement, so it takes the rest of the expression
      {"if (a) 1 else 2 + 3", "(if a 1 (+ 2 3))"},

      // inside blocks
      {"{ if (a) { return 1 }\n return 2 }",
       "(block (if a (block (return 1))) (return 2))"},
      {"{ if (a) b\n else c }", "(block (if a b c))"},
      {"{ if (a) { val x = 1 } }",
       "(block (if a (block (val x <none> 1))))"},
      {"{ if (a) { }\n(1) }", "(block (if a (block)) 1)"},

      // broken input still gives a tree, and else is not swallowed
      {"if (a) else x", "(if a <error> x)"},
      {"if () b", "(if <error> b)"},
      {"if (a)", "(if a <error>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, IfDiagnostics)
{
  {
    const auto l_Diagnostics = parse_diagnostics("if (a) { b } else { c }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("if (a) b else if (c) d");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    // one mistake, and the else is still found
    const auto l_Diagnostics = parse_diagnostics("if (a) else x");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("if () b");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, IfRange)
{
  const char *l_Codes[] = {"if (a) b", "if (a) { b }", "if (a) b else c",
                           "if (a) { b } else { c }"};
  const u32 l_Lengths[] = {8, 12, 15, 23};

  for (u32 i = 0; i < 4; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).kind(), Lode::NodeKind::IfExpr);
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, While)
{
  const TreeCase l_Cases[] = {
      // the body is a block or a single statement
      {"while (a) b", "(while a b)"},
      {"while (a) { b }", "(while a (block b))"},
      {"while (a) {}", "(while a (block))"},
      {"while (a) { b c }", "(while a (block b c))"},
      {"while (a) return 1", "(while a (return 1))"},
      {"while (a)\nb", "(while a b)"},
      {"while (a)\n{ b }", "(while a (block b))"},

      // the condition is any expression
      {"while (a < b) c", "(while (< a b) c)"},
      {"while (f(1)) c", "(while (call f 1) c)"},
      {"while (!a) c", "(while (not a) c)"},
      {"while (true) c", "(while true c)"},
      {"while ((a)) c", "(while a c)"},
      {"while (a == b) { c }", "(while (== a b) (block c))"},

      // loops nest, and the inner one belongs to the outer body
      {"while (a) while (b) c", "(while a (while b c))"},
      {"while (a) { while (b) { c } }",
       "(while a (block (while b (block c))))"},
      {"while (a) { while (b) { c } d }",
       "(while a (block (while b (block c)) d))"},

      // together with if
      {"if (a) while (b) c", "(if a (while b c))"},
      {"if (a) while (b) c else d", "(if a (while b c) d)"},
      {"if (a) b else while (c) d", "(if a b (while c d))"},
      {"while (a) if (b) c else d", "(while a (if b c d))"},
      {"while (a) { if (b) { return 1 } }",
       "(while a (block (if b (block (return 1)))))"},

      // inside blocks
      {"{ while (a) { b }\n c }", "(block (while a (block b)) c)"},
      {"{ while (a) b\n c }", "(block (while a b) c)"},
      {"{ while (a) b; c }", "(block (while a b) c)"},
      {"{ val i = 0\n while (i < 3) { i } }",
       "(block (val i <none> 0) (while (< i 3) (block i)))"},
      {"{ while (a) { }\n(1) }", "(block (while a (block)) 1)"},
      {"{ while (a) { val x = 1 } }",
       "(block (while a (block (val x <none> 1))))"},

      // broken input still gives a tree
      {"while () b", "(while <error> b)"},
      {"while (a)", "(while a <error>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, WhileDiagnostics)
{
  {
    const auto l_Diagnostics =
        parse_diagnostics("while (a) { b }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics =
        parse_diagnostics("{ while (a) { while (b) c } d }");
    EXPECT_EQ(l_Diagnostics.size(), 0);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("while () b");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
  {
    // the body is missing
    const auto l_Diagnostics = parse_diagnostics("while (a)");
    ASSERT_EQ(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
  {
    // a while has no value, so the parser refuses it where an expression is expected
    const auto l_Diagnostics =
        parse_diagnostics("val x = while (a) b");
    ASSERT_GE(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
  {
    const auto l_Diagnostics = parse_diagnostics("1 + while (a) b");
    ASSERT_GE(l_Diagnostics.size(), 1);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedExpression);
  }
}

TEST(Parser, WhileRange)
{
  const char *l_Codes[] = {"while (a) b", "while (a) { b }",
                           "while (a) return 1"};
  const u32 l_Lengths[] = {11, 15, 18};

  for (u32 i = 0; i < 3; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).kind(), Lode::NodeKind::WhileStmt);
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, BlockRange)
{
  const char *l_Codes[] = {"{}", "{ return 5 }", "{ return 5"};
  const u32 l_Lengths[] = {2, 12, 10};

  for (u32 i = 0; i < 3; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, LogicalTrees)
{
  const TreeCase l_Cases[] = {
      {"a && b", "(&& a b)"},
      {"a || b", "(|| a b)"},

      // left associative
      {"a && b && c", "(&& (&& a b) c)"},
      {"a || b || c", "(|| (|| a b) c)"},

      // && binds tighter than ||
      {"a || b && c", "(|| a (&& b c))"},
      {"a && b || c", "(|| (&& a b) c)"},
      {"(a || b) && c", "(&& (|| a b) c)"},

      // both bind looser than equality and everything above it
      {"a == b && c != d", "(&& (== a b) (!= c d))"},
      {"a < b || c + 1 > d", "(|| (< a b) (> (+ c 1) d))"},
      {"!a && -b", "(&& (not a) (neg b))"},

      // but tighter than assignment
      {"x = a || b", "(= x (|| a b))"},

      // the line continues after the operator
      {"a &&\nb", "(&& a b)"},
      {"a ||\nb", "(|| a b)"},

      // a missing side still gives a tree
      {"a &&", "(&& a <error>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, BreakContinueTrees)
{
  const TreeCase l_Cases[] = {
      {"break", "(break)"},
      {"continue", "(continue)"},
      {"break;", "(break)"},
      {"continue;", "(continue)"},

      {"while (a) break", "(while a (break))"},
      {"while (a) continue", "(while a (continue))"},
      {"while (a) { x\n break }", "(while a (block x (break)))"},
      {"{ break; continue; }", "(block (break) (continue))"},
      {"{ break\n x }", "(block (break) x)"},

      {"if (a) break else continue", "(if a (break) (continue))"},
      {"if (a) break; else x", "(if a (break) x)"},
      {"if (a) { continue }", "(if a (block (continue)))"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
    // being outside a loop is the checker's business
    EXPECT_EQ(parse_diagnostics(i_Case.code).size(), 0);
  }
}

// The semicolon is consumed but not part of the node
TEST(Parser, BreakContinueRange)
{
  const char *l_Codes[] = {"break", "break;", "continue", "continue;"};
  const u32 l_Lengths[] = {5, 5, 8, 8};

  for (u32 i = 0; i < 4; ++i) {
    SCOPED_TRACE(l_Codes[i]);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = l_Codes[i];

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, 0);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, l_Lengths[i]);
  }
}

TEST(Parser, IncDecTrees)
{
  const TreeCase l_Cases[] = {
      {"x++", "(post++ x)"},
      {"x--", "(post-- x)"},
      {"++x", "(pre++ x)"},
      {"--x", "(pre-- x)"},

      // tighter than every infix operator
      {"a++ + b", "(+ (post++ a) b)"},
      {"a + b++", "(+ a (post++ b))"},
      {"++a + b", "(+ (pre++ a) b)"},
      {"a * ++b", "(* a (pre++ b))"},
      {"a - --b", "(- a (pre-- b))"},
      {"a+++b", "(+ (post++ a) b)"},
      {"a---b", "(- (post-- a) b)"},
      {"x = y++", "(= x (post++ y))"},
      {"x += --y", "(+= x (pre-- y))"},

      // postfix binds tighter than prefix
      {"-a++", "(neg (post++ a))"},
      {"!a--", "(not (post-- a))"},
      {"++a++", "(pre++ (post++ a))"},
      {"x++ ++", "(post++ (post++ x))"},

      // the parser does not care whether the target can be written
      {"5++", "(post++ 5)"},
      {"++5", "(pre++ 5)"},
      {"(x)++", "(post++ x)"},
      {"++(a+b)", "(pre++ (+ a b))"},
      {"f()++", "(post++ (call f))"},
      {"f(a++, --b)", "(call f (post++ a) (pre-- b))"},

      // a postfix operator on a new line starts the next statement
      {"{ x\n++y }", "(block x (pre++ y))"},
      {"{ x\n--y }", "(block x (pre-- y))"},
      {"{ x++\ny }", "(block (post++ x) y)"},

      // missing operand still gives a tree
      {"++", "(pre++ <error>)"},
      {"--", "(pre-- <error>)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

TEST(Parser, IncDecRange)
{
  struct Row
  {
    const char *code;
    u32 start;
    u32 length;
  };

  const Row l_Rows[] = {
      {"x++", 0, 3},     {"++x", 0, 3},     {"x ++", 0, 4},
      {"++ x", 0, 4},    {"f()++", 0, 5},   {"  x--", 2, 3},
      {"  --x", 2, 3},   {"  ++abc", 2, 5},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.code);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = i_Row.code;

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    EXPECT_TRUE(l_Diagnostics.empty());
    ASSERT_TRUE(l_Ast.root.is_valid());
    EXPECT_EQ(l_Ast.get(l_Ast.root).kind(), Lode::NodeKind::IncExpr);
    EXPECT_EQ(l_Ast.get(l_Ast.root).start, i_Row.start);
    EXPECT_EQ(l_Ast.get(l_Ast.root).length, i_Row.length);
  }
}

// Also inside brackets, where lines are otherwise joined
TEST(Parser, PostfixNeedsTheSameLineInsideParentheses)
{
  const char *l_Codes[] = {"f(x\n++)", "(x\n--)"};

  for (const char *i_Code : l_Codes) {
    SCOPED_TRACE(i_Code);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;
    const Low::Util::String l_Code = i_Code;

    Lode::tokenize(l_Code, l_TokenStream, l_Diagnostics);
    Lode::parse_snippet(l_Code, l_TokenStream, l_NameTable, l_Ast,
                        l_Diagnostics);

    EXPECT_FALSE(l_Diagnostics.empty());
  }
}

TEST(Parser, MemberAccess)
{
  const TreeCase l_Cases[] = {
      {"a.b", "(. a b)"},
      {"a.b.c", "(. (. a b) c)"},
      // binds tighter than every operator
      {"-a.b", "(neg (. a b))"},
      {"a.b+c.d*2", "(+ (. a b) (* (. c d) 2))"},
      // next to the other postfixes
      {"f(x).y", "(. (call f x) y)"},
      {"a.b()", "(call (. a b))"},
      {"a.b++", "(post++ (. a b))"},
      {"a.b = 1", "(= (. a b) 1)"},
      {"a.b += c.d", "(+= (. a b) (. c d))"},
      // a dot continues the line, on either side of the break
      {"a\n.b", "(. a b)"},
      {"a\n  .b\n  .c", "(. (. a b) c)"},
      {"a.\nb", "(. a b)"},
  };

  for (const TreeCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.code);
    EXPECT_STREQ(parse_to_string(i_Case.code).c_str(), i_Case.tree);
  }
}

// The missing name is reported and nothing after it is swallowed
TEST(Parser, MemberWithoutName)
{
  const char *l_Sources[] = {
      "func f() { a. }",
      "func f() { a. 1 }",
  };

  for (const char *i_Source : l_Sources) {
    SCOPED_TRACE(i_Source);

    Lode::Ast l_Ast;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::NameTable l_NameTable;
    Low::Util::List<Lode::Token> l_TokenStream;

    Lode::tokenize(i_Source, l_TokenStream, l_Diagnostics);
    Lode::parse(i_Source, l_TokenStream, l_NameTable, l_Ast,
                l_Diagnostics);

    ASSERT_EQ(l_Diagnostics.size(), 1u);
    EXPECT_EQ(l_Diagnostics[0].code,
              Lode::DiagnosticsCode::ExpectedName);
  }
}