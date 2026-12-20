#include <gtest/gtest.h>

#include "LodeNameTable.h"
#include "LodeScopes.h"
#include "LodeTypes.h"

static Lode::SymbolId add_local(Lode::SymbolTable &p_Symbols,
                                const Lode::NameId p_Name,
                                const Lode::TypeId p_Type)
{
  Lode::Symbol l_Symbol;
  l_Symbol.kind = Lode::SymbolKind::Local;
  l_Symbol.name = p_Name;
  l_Symbol.type = p_Type;
  l_Symbol.is_mutable = false;
  return p_Symbols.add_symbol(l_Symbol);
}

static Lode::FunctionId add_func(Lode::SymbolTable &p_Symbols,
                                 const Lode::NameId p_Name,
                                 const Low::Util::List<Lode::TypeId> &p_Params,
                                 const Lode::TypeId p_Return)
{
  Lode::FunctionSignature l_Signature;
  l_Signature.name = p_Name;
  l_Signature.parameters = p_Params;
  l_Signature.return_type = p_Return;
  return p_Symbols.add_function(l_Signature);
}

TEST(Scopes, SymbolTableKeepsWhatWasAdded)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::SymbolId l_Id = add_local(l_Symbols, l_X, Lode::g_TypeInt);

  EXPECT_TRUE(l_Id.is_valid());
  EXPECT_EQ(l_Symbols.get(l_Id).name, l_X);
  EXPECT_EQ(l_Symbols.get(l_Id).type, Lode::g_TypeInt);
}

TEST(Scopes, LookupFindsDeclaredName)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::SymbolId l_Sym = add_local(l_Symbols, l_X, Lode::g_TypeInt);

  l_Scopes.push();
  EXPECT_TRUE(l_Scopes.declare(l_X, l_Sym));
  EXPECT_EQ(l_Scopes.lookup(l_X), l_Sym);
}

TEST(Scopes, UnknownNameIsInvalid)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::NameId l_Y = l_Names.insert("y");

  l_Scopes.push();
  l_Scopes.declare(l_X, add_local(l_Symbols, l_X, Lode::g_TypeInt));

  EXPECT_FALSE(l_Scopes.lookup(l_Y).is_valid());
}

TEST(Scopes, UnknownNameInEmptyScopeIsInvalid)
{
  Lode::NameTable l_Names;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");

  l_Scopes.push();
  EXPECT_FALSE(l_Scopes.lookup(l_X).is_valid());
}

TEST(Scopes, LookupWalksOutward)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::NameId l_A = l_Names.insert("a");
  const Lode::SymbolId l_SymX = add_local(l_Symbols, l_X, Lode::g_TypeInt);
  const Lode::SymbolId l_SymA = add_local(l_Symbols, l_A, Lode::g_TypeInt);

  l_Scopes.push(); // file
  l_Scopes.declare(l_X, l_SymX);
  l_Scopes.push(); // function
  l_Scopes.declare(l_A, l_SymA);
  l_Scopes.push(); // block

  EXPECT_EQ(l_Scopes.lookup(l_A), l_SymA);
  EXPECT_EQ(l_Scopes.lookup(l_X), l_SymX);
}

TEST(Scopes, InnerNameShadowsOuter)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::SymbolId l_Outer = add_local(l_Symbols, l_X, Lode::g_TypeInt);
  const Lode::SymbolId l_Inner = add_local(l_Symbols, l_X, Lode::g_TypeBool);

  l_Scopes.push();
  l_Scopes.declare(l_X, l_Outer);
  l_Scopes.push();

  EXPECT_TRUE(l_Scopes.declare(l_X, l_Inner));
  EXPECT_EQ(l_Scopes.lookup(l_X), l_Inner);
}

TEST(Scopes, PopBringsTheOuterNameBack)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::SymbolId l_Outer = add_local(l_Symbols, l_X, Lode::g_TypeInt);
  const Lode::SymbolId l_Inner = add_local(l_Symbols, l_X, Lode::g_TypeBool);

  l_Scopes.push();
  l_Scopes.declare(l_X, l_Outer);
  l_Scopes.push();
  l_Scopes.declare(l_X, l_Inner);
  l_Scopes.pop();

  EXPECT_EQ(l_Scopes.lookup(l_X), l_Outer);
}

TEST(Scopes, PoppedNamesAreGone)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_A = l_Names.insert("a");

  l_Scopes.push();
  l_Scopes.push();
  l_Scopes.declare(l_A, add_local(l_Symbols, l_A, Lode::g_TypeInt));
  l_Scopes.pop();

  EXPECT_FALSE(l_Scopes.lookup(l_A).is_valid());
}

TEST(Scopes, DuplicateInSameScopeIsRejected)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");
  const Lode::SymbolId l_First = add_local(l_Symbols, l_X, Lode::g_TypeInt);
  const Lode::SymbolId l_Second = add_local(l_Symbols, l_X, Lode::g_TypeInt);

  l_Scopes.push();
  EXPECT_TRUE(l_Scopes.declare(l_X, l_First));
  EXPECT_FALSE(l_Scopes.declare(l_X, l_Second));
  // the first declaration stays
  EXPECT_EQ(l_Scopes.lookup(l_X), l_First);
}

TEST(Scopes, SameNameInSiblingScopesIsFine)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;
  Lode::ScopeStack l_Scopes;

  const Lode::NameId l_X = l_Names.insert("x");

  l_Scopes.push();
  l_Scopes.push();
  EXPECT_TRUE(l_Scopes.declare(l_X, add_local(l_Symbols, l_X, Lode::g_TypeInt)));
  l_Scopes.pop();
  l_Scopes.push();
  EXPECT_TRUE(l_Scopes.declare(l_X, add_local(l_Symbols, l_X, Lode::g_TypeInt)));
}

TEST(Functions, FindsByNameAndArguments)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Add = l_Names.insert("add");
  const Lode::FunctionId l_Id = add_func(
      l_Symbols, l_Add, {Lode::g_TypeInt, Lode::g_TypeInt}, Lode::g_TypeInt);

  const Lode::FunctionId l_Found =
      l_Symbols.find_function(l_Add, {Lode::g_TypeInt, Lode::g_TypeInt});

  EXPECT_TRUE(l_Found.is_valid());
  EXPECT_EQ(l_Found, l_Id);
  EXPECT_EQ(l_Symbols.get_function(l_Found).return_type, Lode::g_TypeInt);
}

TEST(Functions, WrongNameIsNotFound)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Add = l_Names.insert("add");
  const Lode::NameId l_Sub = l_Names.insert("sub");
  add_func(l_Symbols, l_Add, {Lode::g_TypeInt}, Lode::g_TypeInt);

  EXPECT_FALSE(l_Symbols.find_function(l_Sub, {Lode::g_TypeInt}).is_valid());
}

TEST(Functions, WrongArgumentCountIsNotFound)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Add = l_Names.insert("add");
  add_func(l_Symbols, l_Add, {Lode::g_TypeInt, Lode::g_TypeInt},
           Lode::g_TypeInt);

  EXPECT_FALSE(l_Symbols.find_function(l_Add, {Lode::g_TypeInt}).is_valid());
  EXPECT_FALSE(l_Symbols
                   .find_function(l_Add, {Lode::g_TypeInt, Lode::g_TypeInt,
                                          Lode::g_TypeInt})
                   .is_valid());
  EXPECT_FALSE(l_Symbols.find_function(l_Add, {}).is_valid());
}

TEST(Functions, WrongArgumentTypeIsNotFound)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Add = l_Names.insert("add");
  add_func(l_Symbols, l_Add, {Lode::g_TypeInt, Lode::g_TypeInt},
           Lode::g_TypeInt);

  EXPECT_FALSE(l_Symbols
                   .find_function(l_Add, {Lode::g_TypeInt, Lode::g_TypeBool})
                   .is_valid());
}

TEST(Functions, OverloadsAreToldApartByParameterTypes)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_F = l_Names.insert("f");
  const Lode::FunctionId l_Int =
      add_func(l_Symbols, l_F, {Lode::g_TypeInt}, Lode::g_TypeInt);
  const Lode::FunctionId l_Bool =
      add_func(l_Symbols, l_F, {Lode::g_TypeBool}, Lode::g_TypeBool);

  EXPECT_EQ(l_Symbols.find_function(l_F, {Lode::g_TypeInt}), l_Int);
  EXPECT_EQ(l_Symbols.find_function(l_F, {Lode::g_TypeBool}), l_Bool);
}

TEST(Functions, ErrorArgumentMatchesAnything)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Add = l_Names.insert("add");
  const Lode::FunctionId l_Id = add_func(
      l_Symbols, l_Add, {Lode::g_TypeInt, Lode::g_TypeInt}, Lode::g_TypeInt);

  EXPECT_EQ(l_Symbols.find_function(l_Add, {Lode::g_TypeError, Lode::g_TypeInt}),
            l_Id);
}

TEST(Functions, NoParametersAndLaterDeclaredFunctions)
{
  Lode::NameTable l_Names;
  Lode::SymbolTable l_Symbols;

  const Lode::NameId l_Main = l_Names.insert("main");
  const Lode::NameId l_Helper = l_Names.insert("helper");
  add_func(l_Symbols, l_Main, {}, Lode::g_TypeInt);
  const Lode::FunctionId l_HelperId =
      add_func(l_Symbols, l_Helper, {}, Lode::g_TypeVoid);

  EXPECT_EQ(l_Symbols.find_function(l_Helper, {}), l_HelperId);
}
