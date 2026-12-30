#include "LodeCheckerTestUtil.h"

// Structs registered from C++: layout, slot counts and type checking.

// Never run, the checker only needs a pointer
static void native_struct_stub(Lode::NativeContext &p_Context)
{
}

struct TestStructs
{
  Lode::TypeId vector2;
  Lode::TypeId vector3;
  Lode::TypeId quaternion;
  Lode::TypeId transform;
};

static TestStructs register_structs(Lode::Environment &p_Environment)
{
  const Lode::TypeId l_Float = Lode::g_TypeFloat;

  TestStructs l_Types;
  l_Types.vector2 = p_Environment.add_struct(
      "Vector2", {{"x", l_Float}, {"y", l_Float}});
  l_Types.vector3 = p_Environment.add_struct(
      "Vector3", {{"x", l_Float}, {"y", l_Float}, {"z", l_Float}});
  l_Types.quaternion = p_Environment.add_struct(
      "Quaternion",
      {{"x", l_Float}, {"y", l_Float}, {"z", l_Float}, {"w", l_Float}});
  l_Types.transform = p_Environment.add_struct(
      "Transform", {{"position", l_Types.vector3},
                    {"rotation", l_Types.quaternion},
                    {"layer", Lode::g_TypeInt}});
  return l_Types;
}

// ------------------------------------------------------------ registering

TEST(Struct, FieldsGetOffsetsInOrder)
{
  Lode::Environment l_Environment;
  const TestStructs l_Types = register_structs(l_Environment);

  const Lode::TypeEntry &l_Entry =
      l_Environment.types.get(l_Types.vector3);
  EXPECT_EQ(l_Entry.kind, Lode::TypeKind::Struct);
  EXPECT_STREQ(l_Entry.name.c_str(), "Vector3");
  EXPECT_EQ(l_Entry.slots, 3u);
  EXPECT_TRUE(l_Entry.has_default);

  ASSERT_EQ(l_Entry.fields.size(), 3u);
  const char *l_Names[] = {"x", "y", "z"};
  for (u32 i = 0; i < 3; ++i) {
    EXPECT_STREQ(l_Entry.fields[i].name.c_str(), l_Names[i]);
    EXPECT_EQ(l_Entry.fields[i].type, Lode::g_TypeFloat);
    EXPECT_EQ(l_Entry.fields[i].offset, i);
  }

  EXPECT_EQ(l_Environment.types.find("Vector3"), l_Types.vector3);
}

TEST(Struct, NestedStructsTakeAllTheirSlots)
{
  Lode::Environment l_Environment;
  const TestStructs l_Types = register_structs(l_Environment);

  const Lode::TypeEntry &l_Entry =
      l_Environment.types.get(l_Types.transform);
  EXPECT_EQ(l_Entry.slots, 8u);

  ASSERT_EQ(l_Entry.fields.size(), 3u);
  EXPECT_EQ(l_Entry.fields[0].offset, 0u);
  EXPECT_EQ(l_Entry.fields[1].offset, 3u);
  EXPECT_EQ(l_Entry.fields[2].offset, 7u);
}

TEST(Struct, NoDefaultIfAFieldHasNone)
{
  Lode::Environment l_Environment;
  const Lode::TypeId l_Without = l_Environment.types.add(
      Lode::TypeKind::Int, "nodefault", false, 1);

  const Lode::TypeId l_Struct = l_Environment.add_struct(
      "Odd", {{"a", Lode::g_TypeInt}, {"b", l_Without}});
  // and it is passed on to whatever contains it
  const Lode::TypeId l_Outer =
      l_Environment.add_struct("Outer", {{"odd", l_Struct}});

  EXPECT_FALSE(l_Environment.types.get(l_Struct).has_default);
  EXPECT_FALSE(l_Environment.types.get(l_Outer).has_default);
}

TEST(Struct, NativesCountSlotsAndNotParameters)
{
  Lode::Environment l_Environment;
  const TestStructs l_Types = register_structs(l_Environment);

  l_Environment.add_function("scale",
                             {l_Types.vector3, Lode::g_TypeFloat},
                             l_Types.vector3, &native_struct_stub);
  l_Environment.add_function("layer_of", {l_Types.transform},
                             Lode::g_TypeInt, &native_struct_stub);

  ASSERT_EQ(l_Environment.functions.size(), 2u);
  EXPECT_EQ(l_Environment.functions[0].function.param_slots, 4u);
  EXPECT_EQ(l_Environment.functions[0].function.return_slots, 3u);
  EXPECT_EQ(l_Environment.functions[1].function.param_slots, 8u);
  EXPECT_EQ(l_Environment.functions[1].function.return_slots, 1u);
}

// ------------------------------------------------------------ checker

static void register_struct_environment(
    Lode::Environment &p_Environment)
{
  const TestStructs l_Types = register_structs(p_Environment);

  p_Environment.add_function(
      "make", {Lode::g_TypeFloat, Lode::g_TypeFloat}, l_Types.vector2,
      &native_struct_stub);
  p_Environment.add_function("length", {l_Types.vector2},
                             Lode::g_TypeFloat, &native_struct_stub);
  p_Environment.add_function("length", {l_Types.vector3},
                             Lode::g_TypeFloat, &native_struct_stub);

  const Lode::TypeId l_Without = p_Environment.types.add(
      Lode::TypeKind::Int, "nodefault", false, 1);
  p_Environment.add_struct("Odd", {{"a", l_Without}});
}

TEST(StructChecker, AcceptedAndRejected)
{
  const DiagnosticCase l_Cases[] = {
      {"func f(a: Vector2): Vector2 { return a }", {}},
      {"func f(a: Transform) { val b: Transform = a }", {}},
      {"func f() { var v: Vector2 }", {}},
      {"func f(a: Vector2, b: Vector2) { var v = a\n v = b }", {}},
      {"func f(a: Vector3): float { return length(a) }", {}},
      {"func f(): float { return length(make(1, 2)) }", {}},
      {"func g(a: Vector2): Vector2 { return a }\n"
       "func f(): Vector2 { return g(make(1.0, 2.0)) }",
       {}},

      {"func f() { var v: Vector9 }", {{DC::UnknownType, 1}}},
      {"func f() { var v: Odd }", {{DC::NoDefaultValue, 1}}},
      {"func f() { length(1.0) }", {{DC::NoMatchingFunction, 1}}},
      {"func f(a: Vector2): int { return a }",
       {{DC::TypeMismatch, 1}}},
      // same layout or not, different types do not mix
      {"func f(a: Vector3) { val b: Vector2 = a }",
       {{DC::TypeMismatch, 1}}},
      {"func f(a: Vector2) { if (a) {} }", {{DC::TypeMismatch, 1}}},
      {"func f(a: Vector2) { val b = a == a }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f(a: Vector2) { val b = a + a }",
       {{DC::OperatorNotDefined, 1}}},
      {"func f(a: Vector2) { val b = int(a) }",
       {{DC::InvalidCast, 1}}},
      {"func length(a: Vector2): float { return 1.0 }",
       {{DC::DuplicateFunction, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.source.c_str());

    Checked l_Checked;
    register_struct_environment(l_Checked.environment);
    check_file(l_Checked, i_Case.source);

    EXPECT_EQ(l_Checked.ok, i_Case.expected.empty());
    ASSERT_EQ(l_Checked.diagnostics.size(), i_Case.expected.size());

    for (u32 i = 0; i < i_Case.expected.size(); ++i) {
      EXPECT_EQ(l_Checked.diagnostics[i].code, i_Case.expected[i].code);
      EXPECT_EQ(l_Checked.diagnostics[i].line, i_Case.expected[i].line);
    }
  }
}

// The compiler asks the check result for slot counts
TEST(StructChecker, ResultKnowsTheSlots)
{
  Checked l_Checked;
  const TestStructs l_Types = register_structs(l_Checked.environment);
  check_file(l_Checked, "func f(a: Transform) {}");
  ASSERT_TRUE(l_Checked.ok);

  EXPECT_EQ(l_Checked.result.slots_of(l_Types.vector2), 2u);
  EXPECT_EQ(l_Checked.result.slots_of(l_Types.transform), 8u);
  EXPECT_EQ(l_Checked.result.node_types[item_param(l_Checked, 0, 0)
                                            .index],
            l_Types.transform);
}
