#pragma once

#include "LodeAst.h"
#include "LodeChecker.h"
#include "LodeDiagnostics.h"
#include "LodeEnvironment.h"
#include "LodeVm.h"
#include "LowUtilContainers.h"

namespace Lode {
  struct CompileResult
  {
    // The chunk of a function is first_chunk + its FunctionId.index
    u32 first_chunk = 0;
  };

  bool compile(const Environment &p_Environment,
               const Low::Util::StringView p_Code, const Ast &p_Ast,
               const CheckResult &p_Check, Vm &p_Vm,
               Low::Util::List<Diagnostic> &p_Diagnostics,
               CompileResult &p_Result);
} // namespace Lode
