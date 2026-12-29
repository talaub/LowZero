#pragma once

#include "LodeAst.h"
#include "LodeNameTable.h"
#include "LodeTypes.h"

namespace Lode {
  struct SymbolId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const SymbolId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const SymbolId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  struct FunctionId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const FunctionId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const FunctionId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  enum class SymbolKind : u8
  {
    Param,
    Local
  };

  struct Symbol
  {
    SymbolKind kind;
    NameId name;
    TypeId type;
    NodeId declaration;
    bool is_mutable;
  };

  struct FunctionSignature
  {
    NameId name;
    Low::Util::List<TypeId> parameters;
    TypeId return_type;
    NodeId declaration;
    bool native = false;
    u32 target_index = 0;
  };

  struct SymbolTable
  {
    SymbolId add_symbol(const Symbol &p_Symbol);
    const Symbol &get(const SymbolId p_SymbolId) const;

    FunctionId add_function(FunctionSignature p_Signature);
    const FunctionSignature &
    get_function(const FunctionId p_Id) const;

    FunctionId
    find_function(const NameId p_Name,
                  const Low::Util::List<TypeId> &p_Arguments,
                  bool *p_Ambiguous = nullptr) const;
    FunctionId find_function_exact(
        const NameId p_Name,
        const Low::Util::List<TypeId> &p_Arguments) const;

    bool has_function_with_name(const NameId p_Name) const;

  private:
    Low::Util::List<Symbol> symbols;
    Low::Util::List<FunctionSignature> functions;
  };

  struct ScopeStack
  {
    void push();
    void pop();

    bool declare(const NameId p_Name, const SymbolId p_Symbol);

    SymbolId lookup(const NameId p_Name) const;

  private:
    struct Binding
    {
      NameId name;
      SymbolId symbol;
    };
    Low::Util::List<Low::Util::List<Binding>> scopes;
  };
} // namespace Lode