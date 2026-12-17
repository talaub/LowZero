#include "LodeParser.h"
#include "LodeDiagnostics.h"
#include "LodeLexer.h"

namespace Lode {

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

    u32 cursor = 0;

    const Token &peek() const
    {
      return token_stream[cursor];
    }

    const Token &advance()
    {
      return token_stream[cursor++];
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
      return make_diagnostic(p_Code, token_stream[cursor].start,
                             token_stream[cursor].length,
                             token_stream[cursor].line,
                             token_stream[cursor].col, p_Severity);
    }
  };

  void parse(const Low::Util::StringView p_Code,
             const Low::Util::List<Token> &p_TokenStream,
             NameTable &p_NameTable, Ast &p_Ast,
             Low::Util::List<Diagnostic> &p_Diagnostics)
  {
  }
} // namespace Lode