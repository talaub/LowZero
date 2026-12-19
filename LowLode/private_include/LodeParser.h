#pragma once

#include "LowUtilContainers.h"

#include "LodeNameTable.h"
#include "LodeLexer.h"
#include "LodeAst.h"

namespace Lode {

  void parse_snippet(const Low::Util::StringView p_Code,
                     const Low::Util::List<Token> &p_TokenStream,
                     NameTable &p_NameTable, Ast &p_Ast,
                     Low::Util::List<Diagnostic> &p_Diagnostics);

  void parse(const Low::Util::StringView p_Code,
             const Low::Util::List<Token> &p_TokenStream,
             NameTable &p_NameTable, Ast &p_Ast,
             Low::Util::List<Diagnostic> &p_Diagnostics);
} // namespace Lode