#include <gtest/gtest.h>

#include "LodeTypes.h"

TEST(Types, BuiltinsMatchTheirConstants)
{
  Lode::TypeTable l_Table;

  EXPECT_EQ(l_Table.name(Lode::g_TypeError), "<error>");
  EXPECT_EQ(l_Table.name(Lode::g_TypeNever), "Never");
  EXPECT_EQ(l_Table.name(Lode::g_TypeVoid), "void");
  EXPECT_EQ(l_Table.name(Lode::g_TypeInt), "int");
  EXPECT_EQ(l_Table.name(Lode::g_TypeBool), "bool");
  EXPECT_EQ(l_Table.name(Lode::g_TypeFloat), "float");
  EXPECT_EQ(l_Table.name(Lode::g_TypeName), "Name");

  EXPECT_EQ(l_Table.get(Lode::g_TypeError).kind,
            Lode::TypeKind::Error);
  EXPECT_EQ(l_Table.get(Lode::g_TypeNever).kind,
            Lode::TypeKind::Never);
  EXPECT_EQ(l_Table.get(Lode::g_TypeVoid).kind, Lode::TypeKind::Void);
  EXPECT_EQ(l_Table.get(Lode::g_TypeInt).kind, Lode::TypeKind::Int);
  EXPECT_EQ(l_Table.get(Lode::g_TypeBool).kind, Lode::TypeKind::Bool);
  EXPECT_EQ(l_Table.get(Lode::g_TypeFloat).kind,
            Lode::TypeKind::Float);
  EXPECT_EQ(l_Table.get(Lode::g_TypeName).kind, Lode::TypeKind::Name);
}

TEST(Types, AddAfterBuiltins)
{
  Lode::TypeTable l_Table;
  const Lode::TypeId l_Id =
      l_Table.add(Lode::TypeKind::Int, "myint", true, 1);

  EXPECT_TRUE(l_Id.is_valid());
  EXPECT_EQ(l_Id.index, 7u);
  EXPECT_NE(l_Id, Lode::g_TypeInt);
  EXPECT_EQ(l_Table.name(l_Id), "myint");
}

TEST(Types, DefaultIdIsInvalid)
{
  const Lode::TypeId l_Id;

  EXPECT_FALSE(l_Id.is_valid());
  EXPECT_TRUE(Lode::g_TypeInt.is_valid());
}

TEST(Types, Assignable)
{
  EXPECT_TRUE(Lode::is_assignable(Lode::g_TypeInt, Lode::g_TypeInt));
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeBool, Lode::g_TypeBool));
  EXPECT_FALSE(
      Lode::is_assignable(Lode::g_TypeInt, Lode::g_TypeBool));
  EXPECT_FALSE(
      Lode::is_assignable(Lode::g_TypeBool, Lode::g_TypeInt));
  EXPECT_FALSE(
      Lode::is_assignable(Lode::g_TypeInt, Lode::g_TypeVoid));
}

TEST(Types, ErrorIsAcceptedEverywhere)
{
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeError, Lode::g_TypeInt));
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeInt, Lode::g_TypeError));
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeError, Lode::g_TypeError));
}

TEST(Types, BuiltinsKnowTheirDefaults)
{
  Lode::TypeTable l_Table;

  EXPECT_TRUE(l_Table.get(Lode::g_TypeInt).has_default);
  EXPECT_TRUE(l_Table.get(Lode::g_TypeBool).has_default);

  EXPECT_FALSE(l_Table.get(Lode::g_TypeVoid).has_default);
  EXPECT_FALSE(l_Table.get(Lode::g_TypeNever).has_default);
  EXPECT_FALSE(l_Table.get(Lode::g_TypeError).has_default);
}

TEST(Types, AddedTypeKeepsItsDefaultFlag)
{
  Lode::TypeTable l_Table;
  const Lode::TypeId l_With =
      l_Table.add(Lode::TypeKind::Int, "a", true, 1);
  const Lode::TypeId l_Without =
      l_Table.add(Lode::TypeKind::Int, "b", false, 1);

  EXPECT_TRUE(l_Table.get(l_With).has_default);
  EXPECT_FALSE(l_Table.get(l_Without).has_default);
}

TEST(Types, FindByName)
{
  Lode::TypeTable l_Table;

  EXPECT_EQ(l_Table.find("int"), Lode::g_TypeInt);
  EXPECT_EQ(l_Table.find("bool"), Lode::g_TypeBool);
  EXPECT_EQ(l_Table.find("void"), Lode::g_TypeVoid);
  EXPECT_FALSE(l_Table.find("nope").is_valid());
  EXPECT_FALSE(l_Table.find("").is_valid());
}

TEST(Types, NeverFitsAnywhereButNothingFitsNever)
{
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeNever, Lode::g_TypeInt));
  EXPECT_TRUE(
      Lode::is_assignable(Lode::g_TypeNever, Lode::g_TypeVoid));
  EXPECT_FALSE(
      Lode::is_assignable(Lode::g_TypeInt, Lode::g_TypeNever));
}
