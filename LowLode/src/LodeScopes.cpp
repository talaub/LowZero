#include "LodeScopes.h"
#include "LodeTypes.h"
#include "LowUtilAssert.h"

namespace Lode {
  SymbolId SymbolTable::add_symbol(const Symbol &p_Symbol)
  {
    SymbolId l_Id;
    l_Id.index = static_cast<u32>(symbols.size());
    symbols.push_back(p_Symbol);
    return l_Id;
  }

  const Symbol &SymbolTable::get(const SymbolId p_SymbolId) const
  {
    return symbols[p_SymbolId.index];
  }

  FunctionId SymbolTable::add_function(FunctionSignature p_Signature)
  {
    FunctionId l_Id;
    l_Id.index = static_cast<u32>(functions.size());
    functions.push_back(p_Signature);
    return l_Id;
  }

  const FunctionSignature &
  SymbolTable::get_function(const FunctionId p_Id) const
  {
    return functions[p_Id.index];
  }

  FunctionId SymbolTable::find_function(
      const NameId p_Name, const Low::Util::List<TypeId> &p_Arguments,
      bool *p_Ambiguous) const
  {
    Low::Util::List<FunctionId> l_Candidates;

    for (u32 i = 0; i < functions.size(); ++i) {
      if (functions[i].name == p_Name) {
        if (functions[i].parameters.size() == p_Arguments.size()) {
          bool i_Match = true;
          bool i_Identity = true;
          for (u32 j = 0; j < p_Arguments.size(); ++j) {
            const Conversion i_Conversion = find_conversion(
                p_Arguments[j], functions[i].parameters[j]);
            if (i_Conversion == Conversion::None) {
              i_Match = false;
              break;
            } else if (i_Conversion != Conversion::Identity) {
              i_Identity = false;
            }
          }
          if (i_Match && i_Identity) {
            return FunctionId{i};
          } else if (i_Match) {
            l_Candidates.push_back(FunctionId{i});
          }
        }
      }
    }

    if (l_Candidates.size() == 1) {
      return l_Candidates[0];
    }

    if (l_Candidates.size() > 1 && p_Ambiguous) {
      *p_Ambiguous = true;
    }

    return FunctionId();
  }

  FunctionId SymbolTable::find_function_exact(
      const NameId p_Name,
      const Low::Util::List<TypeId> &p_Arguments) const
  {
    for (u32 i = 0; i < functions.size(); ++i) {
      if (functions[i].name == p_Name) {
        if (functions[i].parameters.size() == p_Arguments.size()) {
          bool i_Match = true;
          for (u32 j = 0; j < p_Arguments.size(); ++j) {
            if (p_Arguments[j] != functions[i].parameters[j]) {
              i_Match = false;
              break;
            }
          }
          if (i_Match) {
            return FunctionId{i};
          }
        }
      }
    }

    return FunctionId();
  }

  bool SymbolTable::has_function_with_name(const NameId p_Name) const
  {

    for (u32 i = 0; i < functions.size(); ++i) {
      if (functions[i].name == p_Name) {
        return true;
      }
    }
    return false;
  }

  void ScopeStack::push()
  {
    scopes.emplace_back();
  }
  void ScopeStack::pop()
  {
    scopes.pop_back();
  }

  bool ScopeStack::declare(const NameId p_Name,
                           const SymbolId p_Symbol)
  {
    _LOW_ASSERT(!scopes.empty());

    for (const Binding &i_Binding : scopes.back()) {
      if (i_Binding.name == p_Name) {
        return false;
      }
    }

    scopes.back().emplace_back(p_Name, p_Symbol);

    return true;
  }

  SymbolId ScopeStack::lookup(const NameId p_Name) const
  {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      for (const Binding &i_Binding : scopes[i]) {
        if (i_Binding.name == p_Name) {
          return i_Binding.symbol;
        }
      }
    }
    return SymbolId();
  }
} // namespace Lode