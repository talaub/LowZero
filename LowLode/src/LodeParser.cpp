#include "LodeParser.h"
#include "LodeAst.h"
#include "LodeDiagnostics.h"
#include "LodeLexer.h"
#include "LowUtilContainers.h"
#include <charconv>

namespace Lode {
  static constexpr u8 g_PrefixPower = 15;

  struct Operator
  {
    TokenKind token;
    u8 left;
    u8 right;
    OperatorKind kind;
    BinaryOp op = BinaryOp::Add;
    AssignOp assign_op = AssignOp::Assign;
  };

  static constexpr Operator g_Operators[] = {
      {TokenKind::OpAssign, 2, 1, OperatorKind::Assign, BinaryOp::Add,
       AssignOp::Assign},
      {TokenKind::OpAddAssign, 2, 1, OperatorKind::Assign,
       BinaryOp::Add, AssignOp::Add},
      {TokenKind::OpSubAssign, 2, 1, OperatorKind::Assign,
       BinaryOp::Add, AssignOp::Sub},
      {TokenKind::OpMulAssign, 2, 1, OperatorKind::Assign,
       BinaryOp::Add, AssignOp::Mul},
      {TokenKind::OpDivAssign, 2, 1, OperatorKind::Assign,
       BinaryOp::Add, AssignOp::Div},
      {TokenKind::OpEquals, 7, 8, OperatorKind::Binary,
       BinaryOp::Equals},
      {TokenKind::OpNotEquals, 7, 8, OperatorKind::Binary,
       BinaryOp::NotEquals},
      {TokenKind::OpLess, 9, 10, OperatorKind::Binary,
       BinaryOp::Less},
      {TokenKind::OpLessEqual, 9, 10, OperatorKind::Binary,
       BinaryOp::LessEqual},
      {TokenKind::OpGreater, 9, 10, OperatorKind::Binary,
       BinaryOp::Greater},
      {TokenKind::OpGreaterEqual, 9, 10, OperatorKind::Binary,
       BinaryOp::GreaterEqual},
      {TokenKind::OpAdd, 11, 12, OperatorKind::Binary, BinaryOp::Add},
      {TokenKind::OpSub, 11, 12, OperatorKind::Binary, BinaryOp::Sub},
      {TokenKind::OpMul, 13, 14, OperatorKind::Binary, BinaryOp::Mul},
      {TokenKind::OpDiv, 13, 14, OperatorKind::Binary, BinaryOp::Div},
      {TokenKind::OpAnd, 5, 6, OperatorKind::Binary,
       BinaryOp::BoolAnd},
      {TokenKind::OpOr, 3, 4, OperatorKind::Binary, BinaryOp::BoolOr},
  };

  static const Operator *get_operator(const TokenKind p_Kind)
  {

    for (u32 i = 0; i < sizeof(g_Operators) / sizeof(Operator); ++i) {
      if (g_Operators[i].token == p_Kind) {
        return &g_Operators[i];
      }
    }

    return nullptr;
  }

  static bool is_infix(const Token &p_Token)
  {
    return get_operator(p_Token.kind) != nullptr;
  }

  struct Parser
  {
    Parser(const Low::Util::StringView p_Code,
           const Low::Util::List<Token> &p_TokenStream,
           NameTable &p_NameTable, Ast &p_Ast,
           Low::Util::List<Diagnostic> &p_Diagnostics)
        : code(p_Code), token_stream(p_TokenStream),
          name_table(p_NameTable), ast(p_Ast),
          diagnostics(p_Diagnostics)
    {
    }

    const Low::Util::StringView code;
    const Low::Util::List<Token> &token_stream;
    NameTable &name_table;
    Ast &ast;
    Low::Util::List<Diagnostic> &diagnostics;

    Low::Util::List<NodeId> scratch;

    u32 bracket_depth = 0;

    u32 cursor = 0;

    bool at_line_start() const
    {
      return peek().first_on_line && bracket_depth == 0;
    }

    bool at_block_end() const
    {
      return peek_kind() == TokenKind::EndOfFile ||
             peek_kind() == TokenKind::CurlyBraceRight ||
             peek_kind() == TokenKind::KwFunc;
    }

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code, const u32 p_Start,
                    const u32 p_Length, const u32 p_Line,
                    const u32 p_Col,
                    const Severity p_Severity = Severity::Error)
    {
      Diagnostic l_Diagnostic;
      l_Diagnostic.reporter = DiagnosticReporter::Parser;
      l_Diagnostic.line = p_Line;
      l_Diagnostic.col = p_Col;
      l_Diagnostic.severity = p_Severity;
      l_Diagnostic.code = p_Code;
      l_Diagnostic.start = p_Start;
      l_Diagnostic.length = p_Length;

      diagnostics.push_back(l_Diagnostic);

      return diagnostics.back();
    }

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code,
                    const Token &p_Token,
                    const Severity p_Severity = Severity::Error)
    {
      return make_diagnostic(p_Code, p_Token.start, p_Token.length,
                             p_Token.line, p_Token.col, p_Severity);
    }

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code,
                    const Severity p_Severity = Severity::Error)
    {
      return make_diagnostic(p_Code, peek().start, peek().length,
                             peek().line, peek().col, p_Severity);
    }

    const Token &previous() const
    {
      _LOW_ASSERT(cursor > 0);
      return token_stream[cursor - 1];
    }

    const Token &peek(const u32 p_LookAhead = 0) const
    {
      if (cursor + p_LookAhead >= token_stream.size()) {
        return token_stream.back();
      }
      return token_stream[cursor + p_LookAhead];
    }

    const TokenKind peek_kind() const
    {
      return token_stream[cursor].kind;
    }

    const Token &advance()
    {
      const Token &l_Token = token_stream[cursor];

      if (cursor < token_stream.size() - 1) {
        cursor++;
      }

      return l_Token;
    }

    bool match(const TokenKind &p_Kind)
    {
      if (peek().kind == p_Kind) {
        advance();
        return true;
      }
      return false;
    }

    bool expect(const TokenKind &p_Kind)
    {
      if (!match(p_Kind)) {

        Diagnostic &diag =
            make_diagnostic(DiagnosticsCode::UnexpectedToken, peek());

        diag.message.append("Unexpected token.");

        return false;
      }
      return true;
    }

    const Low::Util::StringView get_sv(const Token &p_Token)
    {
      return Low::Util::StringView(code.data() + p_Token.start,
                                   p_Token.length);
    }

    float parse_float_value(const Token &p_Token)
    {
      float value = 0.0f;

      const Low::Util::StringView sv = get_sv(p_Token);

      const auto [ptr, ec] =
          std::from_chars(sv.data(), sv.data() + sv.size(), value,
                          std::chars_format::fixed);

      if (ec == std::errc::result_out_of_range) {
        Diagnostic &diag = make_diagnostic(
            DiagnosticsCode::FloatOutOfRange, p_Token);
        diag.message.append("Float literal out of range.");
        return 0.0f;
      }

      _LOW_ASSERT(ec == std::errc{} && ptr == sv.data() + sv.size());
      return value;
    }

    u64 parse_int_value(const Token &p_Token)
    {
      u64 value = 0;

      const Low::Util::StringView sv = get_sv(p_Token);

      const auto [ptr, ec] = std::from_chars(
          sv.data(), sv.data() + sv.size(), value, 10);

      _LOW_ASSERT(ec == std::errc{} && ptr == sv.data() + sv.size());
      return value;
    }

    Name add_name(const Token &p_Token)
    {
      _LOW_ASSERT(p_Token.kind == TokenKind::Identifier);

      Name l_Name;
      l_Name.start = p_Token.start;
      l_Name.length = p_Token.length;
      l_Name.id = name_table.insert(get_sv(p_Token));

      return l_Name;
    }

    bool is_boundary(const Token &p_Token) const
    {
      switch (p_Token.kind) {
      case TokenKind::EndOfFile:
      case TokenKind::ParenRight:
      case TokenKind::CurlyBraceRight:
      case TokenKind::Comma:
      case TokenKind::Semicolon:
      case TokenKind::KwElse:
        return true;
      default:
        return false;
      }
    }

    bool is_boundary() const
    {
      return is_boundary(peek());
    }
  };

  static const NodeId parse_block(Parser &parser);
  static const NodeId parse_statement(Parser &parser);
  static const NodeId parse_expression(Parser &parser,
                                       const u8 p_MinPower = 0);

  static const NodeId parse_atom(Parser &parser)
  {
    const Token &l_Token = parser.peek();
    if (l_Token.kind == TokenKind::KwIf) {
      IfExpr l_Expr;

      parser.advance();
      parser.expect(TokenKind::ParenLeft);
      parser.bracket_depth++;

      l_Expr.condition = parse_expression(parser);

      parser.expect(TokenKind::ParenRight);
      parser.bracket_depth--;

      if (parser.peek_kind() == TokenKind::CurlyBraceLeft) {
        l_Expr.block = parse_block(parser);
      } else {
        l_Expr.block = parse_statement(parser);
      }

      if (parser.peek_kind() == TokenKind::KwElse) {
        parser.advance();

        if (parser.peek_kind() == TokenKind::CurlyBraceLeft) {
          l_Expr.else_block = parse_block(parser);
        } else {
          l_Expr.else_block = parse_statement(parser);
        }
      }

      return parser.ast.add(l_Token.start,
                            parser.previous().end() - l_Token.start,
                            l_Expr);
    } else if (l_Token.kind == TokenKind::OpInc) {
      parser.advance();
      const NodeId l_Operand =
          parse_expression(parser, g_PrefixPower);

      IncExpr l_Expr;
      l_Expr.prefix = true;
      l_Expr.dec = false;
      l_Expr.operand = l_Operand;

      return parser.ast.add(l_Token.start,
                            parser.previous().end() - l_Token.start,
                            l_Expr);
    } else if (l_Token.kind == TokenKind::OpDec) {
      parser.advance();
      const NodeId l_Operand =
          parse_expression(parser, g_PrefixPower);

      IncExpr l_Expr;
      l_Expr.prefix = true;
      l_Expr.dec = true;
      l_Expr.operand = l_Operand;

      return parser.ast.add(l_Token.start,
                            parser.previous().end() - l_Token.start,
                            l_Expr);
    } else if (l_Token.kind == TokenKind::ParenLeft) {
      parser.advance();
      parser.bracket_depth++;
      const NodeId node = parse_expression(parser);
      parser.expect(TokenKind::ParenRight);
      parser.bracket_depth--;

      return node;
    } else if (l_Token.kind == TokenKind::OpSub ||
               l_Token.kind == TokenKind::OpNot) {
      u32 start = l_Token.start;
      parser.advance();

      UnaryExpr expr;
      expr.operand = parse_expression(parser, g_PrefixPower);
      expr.op = l_Token.kind == TokenKind::OpSub ? UnaryOp::Neg
                                                 : UnaryOp::Not;

      return parser.ast.add(
          start, parser.ast.get(expr.operand).end() - start, expr);
    } else if (l_Token.kind == TokenKind::Identifier) {
      parser.advance();
      IdentifierExpr expr{parser.add_name(l_Token)};
      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else if (l_Token.kind == TokenKind::FloatLiteral) {
      parser.advance();
      FloatLiteralExpr expr{parser.parse_float_value(l_Token)};

      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else if (l_Token.kind == TokenKind::IntLiteral) {
      parser.advance();
      IntLiteralExpr expr{parser.parse_int_value(l_Token)};

      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else if (l_Token.kind == TokenKind::NameLiteral) {
      parser.advance();

      Low::Util::StringView l_Text = parser.get_sv(l_Token).substr(1);
      if (!l_Text.empty() && l_Text.back() == '\'') {
        l_Text.remove_suffix(1);
      }

      const Low::Util::String l_NameContent(l_Text);

      Low::Util::Name l_Name(l_NameContent.c_str());
      NameLiteralExpr expr{l_Name.m_Index};

      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else if (l_Token.kind == TokenKind::KwTrue) {
      parser.advance();
      BoolLiteralExpr expr{true};
      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else if (l_Token.kind == TokenKind::KwFalse) {
      parser.advance();
      BoolLiteralExpr expr{false};
      return parser.ast.add(l_Token.start, l_Token.length, expr);
    } else {
      parser.make_diagnostic(DiagnosticsCode::ExpectedExpression);

      const NodeId l_Node =
          parser.ast.add(l_Token.start, l_Token.length, ErrorNode());

      if (!parser.is_boundary(l_Token)) {
        parser.advance();
      }

      return l_Node;
    }
  }

  static const NodeId parse_expression(Parser &parser,
                                       const u8 p_MinPower)
  {
    NodeId left = parse_atom(parser);
    while (!parser.at_line_start() ||
           parser.peek_kind() == TokenKind::Dot) {
      if (parser.peek_kind() == TokenKind::ParenLeft) {
        parser.advance();
        parser.bracket_depth++;

        const u32 i_ScratchMark =
            static_cast<u32>(parser.scratch.size());

        while (parser.peek_kind() != TokenKind::ParenRight &&
               parser.peek_kind() != TokenKind::EndOfFile) {

          if (parser.peek_kind() == TokenKind::Identifier &&
              parser.peek(1).kind == TokenKind::OpAssign) {
            // Reserved for name arguments
            parser.make_diagnostic(DiagnosticsCode::Unsupported,
                                   parser.peek(1));
          }

          const NodeId i_Arg = parse_expression(parser);
          parser.scratch.push_back(i_Arg);

          if (!parser.match(TokenKind::Comma)) {
            break;
          }
        }
        parser.expect(TokenKind::ParenRight);
        parser.bracket_depth--;

        CallExpr expr;
        expr.callee = left;
        expr.arguments = parser.ast.add_children(
            parser.scratch.data() + i_ScratchMark,
            parser.scratch.size() - i_ScratchMark);

        parser.scratch.resize(i_ScratchMark);

        const Node &leftNode = parser.ast.get(left);

        left = parser.ast.add(
            leftNode.start, parser.previous().end() - leftNode.start,
            expr);
      } else if (parser.peek_kind() == TokenKind::OpInc &&
                 !parser.peek().first_on_line) {
        const Node &i_LeftNode = parser.ast.get(left);
        parser.advance();
        IncExpr i_Expr;
        i_Expr.dec = false;
        i_Expr.prefix = false;
        i_Expr.operand = left;
        left = parser.ast.add(
            i_LeftNode.start,
            parser.previous().end() - i_LeftNode.start, i_Expr);
      } else if (parser.peek_kind() == TokenKind::OpDec &&
                 !parser.peek().first_on_line) {
        const Node &i_LeftNode = parser.ast.get(left);
        parser.advance();
        IncExpr i_Expr;
        i_Expr.dec = true;
        i_Expr.prefix = false;
        i_Expr.operand = left;
        left = parser.ast.add(
            i_LeftNode.start,
            parser.previous().end() - i_LeftNode.start, i_Expr);

      } else if (parser.peek_kind() == TokenKind::Dot) {
        parser.advance();
        if (parser.peek_kind() == TokenKind::Identifier) {
          const Node &i_LeftNode = parser.ast.get(left);
          MemberExpr i_Expr;
          i_Expr.name = parser.add_name(parser.peek());
          parser.advance();
          i_Expr.object = left;
          left = parser.ast.add(
              i_LeftNode.start,
              parser.previous().end() - i_LeftNode.start, i_Expr);
        } else {
          parser.make_diagnostic(DiagnosticsCode::ExpectedName,
                                 parser.previous());
        }
      } else {
        break;
      }
    }
    while (is_infix(parser.peek()) && !parser.at_line_start()) {
      const Operator *op = get_operator(parser.peek_kind());
      if (op->left < p_MinPower) {
        break;
      }
      parser.advance();
      const NodeId right = parse_expression(parser, op->right);
      if (op->kind == OperatorKind::Assign) {
        AssignExpr expr;
        expr.target = left;
        expr.op = op->assign_op;
        expr.value = right;

        const Node &leftNode = parser.ast.get(left);
        const Node &rightNode = parser.ast.get(right);

        const u32 rightEnd = rightNode.start + rightNode.length;

        left = parser.ast.add(leftNode.start,
                              rightEnd - leftNode.start, expr);
      } else {
        BinaryExpr expr;
        expr.lhs = left;
        expr.op = op->op;
        expr.rhs = right;

        const Node &leftNode = parser.ast.get(left);
        const Node &rightNode = parser.ast.get(right);

        const u32 rightEnd = rightNode.start + rightNode.length;

        left = parser.ast.add(leftNode.start,
                              rightEnd - leftNode.start, expr);
      }
    }

    return left;
  }

  static const NodeId parse_type(Parser &parser)
  {
    if (parser.peek_kind() == TokenKind::Identifier) {
      const Token &l_Token = parser.peek();
      TypeRef tr;
      tr.name = parser.add_name(l_Token);
      parser.advance();

      return parser.ast.add(l_Token.start, l_Token.length, tr);
    } else {
      const NodeId l_Node =
          parser.ast.add(parser.peek().start, 0, ErrorNode());

      parser.make_diagnostic(DiagnosticsCode::ExpectedType,
                             parser.previous());

      return l_Node;
    }
  }

  static const NodeId parse_var_decl(Parser &parser)
  {
    const Token &l_KwToken = parser.peek();
    parser.advance();

    VarDecl decl;
    decl.kind = l_KwToken.kind == TokenKind::KwVal ? VarKind::Val
                                                   : VarKind::Var;

    if (parser.peek_kind() == TokenKind::Identifier) {
      decl.name = parser.add_name(parser.peek());
      parser.advance();
    } else {
      parser.make_diagnostic(DiagnosticsCode::ExpectedName,
                             parser.previous());
    }

    if (parser.peek_kind() == TokenKind::Colon &&
        !parser.at_line_start()) {
      parser.advance();
      decl.type = parse_type(parser);
    }

    if (parser.peek_kind() == TokenKind::OpAssign &&
        !parser.at_line_start()) {
      parser.advance();
      decl.initializer = parse_expression(parser);
    }

    parser.match(TokenKind::Semicolon);

    return parser.ast.add(l_KwToken.start,
                          parser.previous().end() - l_KwToken.start,
                          decl);
  }

  static const NodeId parse_return(Parser &parser)
  {
    const Token &l_ReturnToken = parser.peek();
    parser.advance();

    ReturnStmt detail;

    if (!parser.at_line_start() && !parser.is_boundary()) {
      detail.value = parse_expression(parser);
    }
    parser.match(TokenKind::Semicolon);

    return parser.ast.add(
        l_ReturnToken.start,
        parser.previous().end() - l_ReturnToken.start, detail);
  }

  static const NodeId parse_while(Parser &parser)
  {
    const Token &l_WhileToken = parser.peek();
    parser.advance();

    WhileStmt l_Stmt;

    parser.expect(TokenKind::ParenLeft);
    parser.bracket_depth++;

    l_Stmt.condition = parse_expression(parser);

    parser.expect(TokenKind::ParenRight);
    parser.bracket_depth--;

    if (parser.peek_kind() == TokenKind::CurlyBraceLeft) {
      l_Stmt.block = parse_block(parser);
    } else {
      l_Stmt.block = parse_statement(parser);
    }

    return parser.ast.add(
        l_WhileToken.start,
        parser.previous().end() - l_WhileToken.start, l_Stmt);
  }

  static const NodeId parse_statement(Parser &parser)
  {
    NodeId l_Node;
    switch (parser.peek_kind()) {
    case TokenKind::KwVal:
    case TokenKind::KwVar:
      l_Node = parse_var_decl(parser);
      break;
    case TokenKind::KwReturn:
      l_Node = parse_return(parser);
      break;
    case TokenKind::KwWhile:
      l_Node = parse_while(parser);
      break;
    case Lode::TokenKind::KwContinue:
      parser.advance();
      l_Node = parser.ast.add(parser.previous().start,
                              parser.previous().end() -
                                  parser.previous().start,
                              ContinueStmt());

      parser.match(TokenKind::Semicolon);

      break;
    case Lode::TokenKind::KwBreak:
      parser.advance();
      l_Node = parser.ast.add(parser.previous().start,
                              parser.previous().end() -
                                  parser.previous().start,
                              BreakStmt());

      parser.match(TokenKind::Semicolon);
      break;
    default: {
      l_Node = parse_expression(parser);
      parser.match(TokenKind::Semicolon);
      break;
    }
    }

    return l_Node;
  }

  static const NodeId parse_block(Parser &parser)
  {
    const Token &l_Opening = parser.peek();
    parser.expect(TokenKind::CurlyBraceLeft);

    StmtBlock block;

    const u32 l_SavedDepth = parser.bracket_depth;
    parser.bracket_depth = 0;

    const u32 l_ScratchMark = parser.scratch.size();
    while (!parser.at_block_end()) {
      while (parser.match(TokenKind::Semicolon)) {
      }

      if (parser.at_block_end()) {
        break;
      }

      const u32 i_SavedCursor = parser.cursor;

      parser.scratch.push_back(parse_statement(parser));

      if (parser.cursor == i_SavedCursor) {
        parser.advance();
      }
    }
    parser.expect(TokenKind::CurlyBraceRight);

    parser.bracket_depth = l_SavedDepth;

    block.statements = parser.ast.add_children(
        parser.scratch.data() + l_ScratchMark,
        parser.scratch.size() - l_ScratchMark);

    parser.scratch.resize(l_ScratchMark);

    return parser.ast.add(l_Opening.start,
                          parser.previous().end() - l_Opening.start,
                          block);
  }

  static const NodeId parse_param(Parser &parser)
  {
    FuncParamDecl decl;
    const u32 l_Start = parser.peek().start;

    if (parser.peek_kind() == TokenKind::Identifier) {
      decl.name = parser.add_name(parser.peek());
      parser.advance();
    } else {
      parser.make_diagnostic(DiagnosticsCode::ExpectedName,
                             parser.previous());
    }

    if (parser.peek_kind() == TokenKind::Colon) {
      parser.advance();
      decl.type = parse_type(parser);
    } else {
      decl.type = parser.ast.add(parser.peek().start, 0, ErrorNode());

      parser.make_diagnostic(DiagnosticsCode::ExpectedType,
                             parser.previous());
    }

    if (parser.peek_kind() == TokenKind::OpAssign) {
      parser.advance();
      decl.default_value = parse_expression(parser);
    }

    return parser.ast.add(l_Start, parser.previous().end() - l_Start,
                          decl);
  }

  static const NodeId parse_func_decl(Parser &parser)
  {
    const Token &l_FuncToken = parser.peek();
    parser.advance();

    FuncDecl decl;

    if (parser.peek_kind() == TokenKind::Identifier) {
      decl.name = parser.add_name(parser.peek());
      parser.advance();
    } else {
      parser.make_diagnostic(DiagnosticsCode::ExpectedName,
                             parser.previous());
    }

    parser.expect(TokenKind::ParenLeft);
    parser.bracket_depth++;

    const u32 l_ScratchMark = parser.scratch.size();
    while (parser.peek_kind() != TokenKind::EndOfFile &&
           parser.peek_kind() != TokenKind::ParenRight) {
      parser.scratch.push_back(parse_param(parser));
      if (!parser.match(TokenKind::Comma)) {
        break;
      }
    }

    parser.expect(TokenKind::ParenRight);
    parser.bracket_depth--;

    decl.parameters = parser.ast.add_children(
        parser.scratch.data() + l_ScratchMark,
        parser.scratch.size() - l_ScratchMark);

    parser.scratch.resize(l_ScratchMark);

    if (parser.peek_kind() == TokenKind::Colon &&
        !parser.at_line_start()) {
      parser.advance();
      decl.return_type = parse_type(parser);
    }

    if (parser.peek_kind() == TokenKind::CurlyBraceLeft) {
      decl.body = parse_block(parser);
    } else {
      parser.make_diagnostic(DiagnosticsCode::ExpectedBlock,
                             parser.previous());
    }

    return parser.ast.add(l_FuncToken.start,
                          parser.previous().end() - l_FuncToken.start,
                          decl);
  }

  void parse_snippet(const Low::Util::StringView p_Code,
                     const Low::Util::List<Token> &p_TokenStream,
                     NameTable &p_NameTable, Ast &p_Ast,
                     Low::Util::List<Diagnostic> &p_Diagnostics)
  {
    Parser parser(p_Code, p_TokenStream, p_NameTable, p_Ast,
                  p_Diagnostics);

    NodeId l_Node;
    switch (parser.peek_kind()) {
    case TokenKind::CurlyBraceLeft:
      l_Node = parse_block(parser);
      break;
    case TokenKind::KwFunc:
      l_Node = parse_func_decl(parser);
      break;
    default:
      l_Node = parse_statement(parser);
      break;
    }

    p_Ast.root = l_Node;
  }

  void parse(const Low::Util::StringView p_Code,
             const Low::Util::List<Token> &p_TokenStream,
             NameTable &p_NameTable, Ast &p_Ast,
             Low::Util::List<Diagnostic> &p_Diagnostics)
  {
    Parser parser(p_Code, p_TokenStream, p_NameTable, p_Ast,
                  p_Diagnostics);

    bool l_InError = false;

    const u32 l_ScratchMarker = parser.scratch.size();

    while (parser.peek_kind() != TokenKind::EndOfFile) {
      while (parser.peek_kind() == TokenKind::Semicolon) {
        parser.advance();
      }
      if (parser.peek_kind() == TokenKind::EndOfFile) {
        break;
      }
      NodeId i_Node;
      switch (parser.peek_kind()) {
      case TokenKind::KwVal:
      case TokenKind::KwVar:
        l_InError = false;
        i_Node = parse_var_decl(parser);
        break;
      case TokenKind::KwFunc:
        l_InError = false;
        i_Node = parse_func_decl(parser);
        break;
      default:
        if (!l_InError) {
          parser.make_diagnostic(DiagnosticsCode::ExpectedDeclaration,
                                 parser.peek());
        }
        parser.advance();
        l_InError = true;
        break;
      }

      if (!l_InError) {
        parser.scratch.push_back(i_Node);
      }
    }

    SourceFile l_File;
    l_File.items = parser.ast.add_children(
        parser.scratch.data() + l_ScratchMarker,
        parser.scratch.size() - l_ScratchMarker);
    parser.scratch.resize(l_ScratchMarker);

    p_Ast.root =
        parser.ast.add(0, static_cast<u32>(p_Code.size()), l_File);
  }
} // namespace Lode