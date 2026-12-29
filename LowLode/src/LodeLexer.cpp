#include "LodeLexer.h"

#include "LodeDiagnostics.h"
#include "LodeOpCodes.h"
#include "LowUtilString.h"
#include "LowUtilAssert.h"

#include <string.h>

namespace Lode {

  struct Keyword
  {
    const char *lexeme;
    u32 length;
    TokenKind kind;
  };

  static constexpr Keyword g_Keywords[] = {
      {"val", 3, TokenKind::KwVal},
      {"var", 3, TokenKind::KwVar},
      {"func", 4, TokenKind::KwFunc},
      {"return", 6, TokenKind::KwReturn},
      {"true", 4, TokenKind::KwTrue},
      {"false", 5, TokenKind::KwFalse},
      {"none", 4, TokenKind::KwNone},
      {"if", 2, TokenKind::KwIf},
      {"for", 3, TokenKind::KwFor},
      {"while", 5, TokenKind::KwWhile},
      {"else", 4, TokenKind::KwElse},
      {"break", 5, TokenKind::KwBreak},
      {"continue", 8, TokenKind::KwContinue},
  };

  static inline bool is_continuation_byte(const char p_Char)
  {
    const u8 byte = static_cast<u8>(p_Char);
    return (byte & 0xC0) == 0x80;
  }

  static inline bool is_digit(const char p_Char)
  {
    return p_Char >= '0' && p_Char <= '9';
  }

  static inline bool is_letter(const char p_Char)
  {
    return (p_Char >= 'A' && p_Char <= 'Z') ||
           (p_Char >= 'a' && p_Char <= 'z');
  }

  static inline bool is_alphanumeric(const char p_Char)
  {
    return is_letter(p_Char) || is_digit(p_Char);
  }

  static inline bool is_whitespace(const char p_Char)
  {
    return p_Char == ' ' || p_Char == '\r' || p_Char == '\t' ||
           p_Char == '\n';
  }

  struct Lexer
  {
    Lexer(const Low::Util::String &p_Input,
          Low::Util::List<Diagnostic> &p_Diagnostics)
        : code(p_Input), diagnostics(p_Diagnostics)
    {
    }

    const char peek() const
    {
      if (at_end()) {
        return '\0';
      }
      return code[reader];
    }

    const char peek_extra() const
    {
      if (at_end() || (reader + 1) >= code.size()) {
        return '\0';
      }
      return code[reader + 1];
    }

    const char advance()
    {
      if (at_end()) {
        return '\0';
      }
      const char c = code[reader++];

      if (c == '\n') {
        col = 1;
        line++;
        first_in_line = true;
      } else if (!is_continuation_byte(c)) {
        col++;
      }

      return c;
    }

    bool at_end() const
    {
      return reader >= code.size();
    }

    bool match(const char p_Char)
    {
      if (peek() == p_Char) {
        advance();
        return true;
      }
      return false;
    }

    u32 reader = 0;

    const Low::Util::String &code;

    u32 line = 1;
    u32 col = 1;

    bool first_in_line = true;

    Low::Util::List<Diagnostic> &diagnostics;

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code, const u32 p_Start,
                    const u32 p_Length, const u32 p_Line,
                    const u32 p_Col,
                    const Severity p_Severity = Severity::Error)
    {
      Diagnostic l_Diagnostic;
      l_Diagnostic.reporter = DiagnosticReporter::Lexer;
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
      return make_diagnostic(p_Code, reader, 0, line, col,
                             p_Severity);
    }

    void skip_trivia()
    {
      while (true) {
        u32 l_CommentLevel = 0;
        while (is_whitespace(peek())) {
          advance();
        }

        if (peek() == '/' && peek_extra() == '/') {
          while (!at_end() && peek() != '\n') {
            advance();
          }
          continue;
        }

        if (peek() == '/' && peek_extra() == '*') {
          const u32 i_StartLine = line;
          const u32 i_StartCol = col;
          const u32 i_Start = reader;
          advance();
          advance();
          l_CommentLevel++;
          while (l_CommentLevel > 0) {
            while (!at_end() &&
                   !(peek() == '*' && peek_extra() == '/')) {
              if (peek() == '/' && peek_extra() == '*') {
                advance();
                advance();
                l_CommentLevel++;
              } else {
                advance();
              }
            }
            if (peek() == '*' && peek_extra() == '/') {
              advance();
              advance();
              l_CommentLevel--;
            } else {
              Diagnostic &i_Diag = make_diagnostic(
                  DiagnosticsCode::UnterminatedBlockComment, i_Start,
                  reader - i_Start, i_StartLine, i_StartCol);
              i_Diag.message = "Unterminated block comment";
              break;
            }
          }
          continue;
        }

        break;
      }
    }

    Token make_token()
    {
      Token l_Token;
      l_Token.col = col;
      l_Token.line = line;
      l_Token.start = reader;
      l_Token.first_on_line = first_in_line;

      first_in_line = false;

      return l_Token;
    }
  };

  void tokenize(const Low::Util::String &p_Input,
                Low::Util::List<Token> &p_TokenStream,
                Low::Util::List<Diagnostic> &p_Diagnostics)
  {
    Lexer l_Lexer(p_Input, p_Diagnostics);

    while (!l_Lexer.at_end()) {
      l_Lexer.skip_trivia();

      if (l_Lexer.at_end()) {
        break;
      }
      Token i_Token = l_Lexer.make_token();

      if (is_digit(l_Lexer.peek()) ||
          (l_Lexer.peek() == '.' && is_digit(l_Lexer.peek_extra()))) {
        i_Token.kind = TokenKind::IntLiteral;
        while (true) {
          if (is_digit(l_Lexer.peek())) {
            l_Lexer.advance();
          } else if (i_Token.kind != TokenKind::FloatLiteral &&
                     l_Lexer.peek() == '.' &&
                     is_digit(l_Lexer.peek_extra())) {
            i_Token.kind = TokenKind::FloatLiteral;
            l_Lexer.advance();
          } else {
            break;
          }
        }
      } else if (is_letter(l_Lexer.peek()) || l_Lexer.peek() == '_') {
        l_Lexer.advance();
        i_Token.kind = TokenKind::Identifier;
        while (is_alphanumeric(l_Lexer.peek()) ||
               l_Lexer.peek() == '_') {
          l_Lexer.advance();
        }

        i_Token.length = l_Lexer.reader - i_Token.start;

        for (u32 i = 0; i < sizeof(g_Keywords) / sizeof(Keyword);
             ++i) {
          if (g_Keywords[i].length == i_Token.length) {
            if (std::memcmp(g_Keywords[i].lexeme,
                            &p_Input.data()[i_Token.start],
                            i_Token.length) == 0) {
              i_Token.kind = g_Keywords[i].kind;
              break;
            }
          }
        }
      } else if (l_Lexer.peek() == '\'') {
        l_Lexer.advance();
        i_Token.kind = TokenKind::NameLiteral;
        while (l_Lexer.peek() != '\'' && !l_Lexer.at_end() &&
               l_Lexer.peek() != '\n') {
          l_Lexer.advance();
        }
        if (!l_Lexer.match('\'')) {
          Diagnostic &i_Diag = l_Lexer.make_diagnostic(
              DiagnosticsCode::UnterminatedName, i_Token.start,
              l_Lexer.reader - i_Token.start, i_Token.line,
              i_Token.col);
          i_Diag.message = "Unterminated name literal";
        }
      } else {
        const char i_Char = l_Lexer.advance();

        switch (i_Char) {
        case '+':
          if (l_Lexer.match('+')) {
            i_Token.kind = TokenKind::OpInc;
          } else if (l_Lexer.match('=')) {
            i_Token.kind = TokenKind::OpAddAssign;
          } else {
            i_Token.kind = TokenKind::OpAdd;
          }
          break;
        case '-':
          if (l_Lexer.match('-')) {
            i_Token.kind = TokenKind::OpDec;
          } else if (l_Lexer.match('=')) {
            i_Token.kind = TokenKind::OpSubAssign;
          } else if (l_Lexer.match('>')) {
            i_Token.kind = TokenKind::Arrow;
          } else {
            i_Token.kind = TokenKind::OpSub;
          }
          break;
        case '*':
          i_Token.kind = l_Lexer.match('=') ? TokenKind::OpMulAssign
                                            : TokenKind::OpMul;
          break;
        case '/':
          i_Token.kind = l_Lexer.match('=') ? TokenKind::OpDivAssign
                                            : TokenKind::OpDiv;
          break;
        case '&': {
          if (l_Lexer.match('&')) {
            i_Token.kind = TokenKind::OpAnd;
          }
          break;
        }
        case '|': {
          if (l_Lexer.match('|')) {
            i_Token.kind = TokenKind::OpOr;
          }
          break;
        }
        case '.':
          i_Token.kind = TokenKind::Dot;
          break;
        case ',':
          i_Token.kind = TokenKind::Comma;
          break;
        case ':':
          i_Token.kind = TokenKind::Colon;
          break;
        case ';':
          i_Token.kind = TokenKind::Semicolon;
          break;
        case '(':
          i_Token.kind = TokenKind::ParenLeft;
          break;
        case ')':
          i_Token.kind = TokenKind::ParenRight;
          break;
        case '{':
          i_Token.kind = TokenKind::CurlyBraceLeft;
          break;
        case '}':
          i_Token.kind = TokenKind::CurlyBraceRight;
          break;
        case '=':
          i_Token.kind = l_Lexer.match('=') ? TokenKind::OpEquals
                                            : TokenKind::OpAssign;
          break;
        case '<':
          i_Token.kind = l_Lexer.match('=') ? TokenKind::OpLessEqual
                                            : TokenKind::OpLess;
          break;
        case '>':
          i_Token.kind = l_Lexer.match('=')
                             ? TokenKind::OpGreaterEqual
                             : TokenKind::OpGreater;
          break;
        case '!':
          if (l_Lexer.match('=')) {
            i_Token.kind = TokenKind::OpNotEquals;
          } else {
            i_Token.kind = TokenKind::OpNot;
          }
          break;

        default:
          while (is_continuation_byte(l_Lexer.peek())) {
            l_Lexer.advance();
          }
          break;
        }
      }

      i_Token.length = l_Lexer.reader - i_Token.start;

      if (i_Token.initialized()) {
        p_TokenStream.push_back(i_Token);
      } else {
        Diagnostic &i_Diag = l_Lexer.make_diagnostic(
            DiagnosticsCode::UnrecognizedToken, i_Token);
        i_Diag.message = "Unrecognized character";
      }
    }

    {
      Token l_EndToken = l_Lexer.make_token();
      l_EndToken.kind = TokenKind::EndOfFile;

      p_TokenStream.push_back(l_EndToken);
    }
  }
} // namespace Lode