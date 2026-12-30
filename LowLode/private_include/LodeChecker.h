#pragma once

#include "LodeAst.h"
#include "LodeDiagnostics.h"
#include "LodeEnvironment.h"
#include "LodeNameTable.h"
#include "LodeScopes.h"
#include "LodeTypes.h"
#include "LowUtilContainers.h"

namespace Lode {
  struct CheckResult
  {
    TypeTable types;
    SymbolTable symbols;

    Low::Util::List<TypeId> node_types;
    Low::Util::List<SymbolId> node_symbols;
    Low::Util::List<FunctionId> node_functions;
    Low::Util::List<TypeId> node_conversions;
    Low::Util::List<u32> node_field_offsets;

    u32 slots_of(const TypeId p_TypeId) const;
  };

  bool check(const Environment &p_Environment,
             const Low::Util::StringView p_Code, const Ast &p_Ast,
             NameTable &p_NameTable,
             Low::Util::List<Diagnostic> &p_Diagnostics,
             CheckResult &p_Result);
} // namespace Lode
