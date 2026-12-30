#include <string>

#include "LodeCheckerTestUtil.h"

#include "LodeChunk.h"
#include "LodeCompiler.h"
#include "LodeVm.h"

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

// ------------------------------------------------------------ running it

// Fields cannot be read in a script yet, so natives build and inspect
// the values

static float read_float(const Lode::NativeContext &p_Context,
                        const u32 p_Slot)
{
  return Lode::slot_to_float(p_Context.read_arg_slot(p_Slot));
}

// (x, y) -> Vector2
static void native_vec(Lode::NativeContext &p_Context)
{
  p_Context.write_return_slot(0, p_Context.read_arg_slot(0));
  p_Context.write_return_slot(1, p_Context.read_arg_slot(1));
}

// x * 10 + y, so swapped slots are noticed
static void native_code(Lode::NativeContext &p_Context)
{
  p_Context.write_return_slot(
      0, Lode::float_to_slot(read_float(p_Context, 0) * 10.0f +
                             read_float(p_Context, 1)));
}

// (Vector2, float) -> float
static void native_add(Lode::NativeContext &p_Context)
{
  p_Context.write_return_slot(
      0, Lode::float_to_slot(read_float(p_Context, 0) +
                             read_float(p_Context, 1) +
                             read_float(p_Context, 2)));
}

// A Transform whose slots are 1 to 8
static void native_make_transform(Lode::NativeContext &p_Context)
{
  for (u32 i = 0; i < 8; ++i) {
    p_Context.write_return_slot(
        i, Lode::float_to_slot(static_cast<float>(i + 1)));
  }
}

// How many slots of a Transform arrived where they belong
static void native_check_transform(Lode::NativeContext &p_Context)
{
  float l_Correct = 0.0f;
  for (u32 i = 0; i < 8; ++i) {
    if (read_float(p_Context, i) == static_cast<float>(i + 1)) {
      l_Correct += 1.0f;
    }
  }
  p_Context.write_return_slot(0, Lode::float_to_slot(l_Correct));
}

struct FloatRow
{
  const char *source;
  float expected;
};

// Runs f() of every row and compares the float it returns
static void expect_floats(const Low::Util::List<FloatRow> &p_Rows);

TEST(StructRun, ValuesSurviveBeingMoved)
{
  expect_floats({
      {"func f(): float { return code(vec(1, 2)) }", 12.0f},
      {"func f(): float { val a = vec(1, 2)\n return code(a) }", 12.0f},
      {"func f(): float { val a = vec(1, 2)\n var b = a\n"
       " return code(b) }",
       12.0f},
      {"func f(): float { var a = vec(1, 2)\n a = vec(3, 4)\n"
       " return code(a) }",
       34.0f},
      // a copy does not follow the original
      {"func f(): float { var a = vec(1, 2)\n val b = a\n"
       " a = vec(3, 4)\n return code(b) * 100.0 + code(a) }",
       1234.0f},
      // the value of an assignment
      {"func f(): float { var a: Vector2\n"
       " return code(a = vec(5, 6)) }",
       56.0f},
      {"func f(): float { var a: Vector2\n return code(a) }", 0.0f},
      {"func f(): float { val x = 7.0\n var a: Vector2\n"
       " return code(a) + x }",
       7.0f},
      // the neighbouring locals stay intact
      {"func f(): float { val p = 1000.0\n var a = vec(1, 2)\n"
       " val q = 2000.0\n a = vec(3, 4)\n return p + q + code(a) }",
       3034.0f},
      // parameters and return values of script functions
      {"func g(n: float, v: Vector2, m: float): Vector2 { return v }\n"
       "func f(): float { return code(g(9, vec(1, 2), 8)) }",
       12.0f},
      {"func f(): float { val a = if (false) vec(1, 2) else vec(3, 4)\n"
       " return code(a) }",
       34.0f},
      // 8 slots, nested structs
      {"func g(t: Transform): Transform { return t }\n"
       "func f(): float { var a: Transform\n a = make_transform()\n"
       " val b = g(a)\n return check_transform(b) }",
       8.0f},
      // unused values are popped completely, or the stack runs full
      {"func f(): float { var i = 0\n while (i < 2000) {\n"
       " val a = vec(1, 2)\n a\n vec(3, 4)\n i++ }\n return 1.0 }",
       1.0f},
      // also the ones waiting when a loop is left early
      {"func f(): float { var i = 0\n while (i < 2000) { i++\n"
       " add(vec(1, 2), if (true) { continue } else { 1.0 }) }\n"
       " return 1.0 }",
       1.0f},
  });
}

static void expect_floats(const Low::Util::List<FloatRow> &p_Rows)
{
  for (const FloatRow &i_Row : p_Rows) {
    SCOPED_TRACE(i_Row.source);

    Checked l_Checked;
    const TestStructs l_Types =
        register_structs(l_Checked.environment);
    const Lode::TypeId l_Float = Lode::g_TypeFloat;
    l_Checked.environment.add_function("vec", {l_Float, l_Float},
                                       l_Types.vector2, &native_vec);
    l_Checked.environment.add_function("code", {l_Types.vector2},
                                       l_Float, &native_code);
    l_Checked.environment.add_function(
        "add", {l_Types.vector2, l_Float}, l_Float, &native_add);
    l_Checked.environment.add_function("make_transform", {},
                                       l_Types.transform,
                                       &native_make_transform);
    l_Checked.environment.add_function("check_transform",
                                       {l_Types.transform}, l_Float,
                                       &native_check_transform);

    check_file(l_Checked, i_Row.source);
    ASSERT_TRUE(l_Checked.ok);

    Lode::Vm l_Vm;
    Low::Util::List<Lode::Diagnostic> l_Diagnostics;
    Lode::CompileResult l_Result;
    ASSERT_TRUE(Lode::compile(l_Checked.environment, l_Checked.code,
                              l_Checked.ast, l_Checked.result, l_Vm,
                              l_Diagnostics, l_Result));

    const Lode::NameId l_Name = l_Checked.names.insert("f");
    const Lode::FunctionId l_Id =
        l_Checked.result.symbols.find_function(l_Name, {});
    ASSERT_TRUE(l_Id.is_valid());

    Lode::Fiber l_Fiber;
    ASSERT_TRUE(l_Vm.push_frame(
        l_Fiber,
        l_Result.first_chunk +
            l_Checked.result.symbols.get_function(l_Id).target_index));
    ASSERT_EQ(l_Vm.run(l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}
TEST(FieldRun, ReadsTheRightSlots)
{
  // make_transform: position 1 2 3, rotation 4 5 6 7
  expect_floats({
      // from a variable
      {"func f(): float { val a = vec(1, 2)\n return a.x }", 1.0f},
      {"func f(): float { val a = vec(1, 2)\n return a.y }", 2.0f},
      {"func f(): float { var t: Transform\n t = make_transform()\n"
       " return t.rotation.w }",
       7.0f},
      {"func f(): float { var t: Transform\n t = make_transform()\n"
       " val q = t.rotation\n"
       " return q.x * 1000.0 + q.y * 100.0 + q.z * 10.0 + q.w }",
       4567.0f},
      // from a value that only exists on the stack
      {"func f(): float { return vec(1, 2).y }", 2.0f},
      {"func f(): float { return make_transform().position.x }", 1.0f},
      {"func f(): float { return make_transform().rotation.w }", 7.0f},
      {"func f(): float { val q = make_transform().rotation\n"
       " return q.x * 1000.0 + q.y * 100.0 + q.z * 10.0 + q.w }",
       4567.0f},
      {"func g(): Vector2 { return vec(8, 9) }\n"
       "func f(): float { return g().y }",
       9.0f},
      {"func f(): float { var a: Vector2\n"
       " return (a = vec(5, 6)).y }",
       6.0f},
      {"func f(): float { return (if (false) vec(1, 2)"
       " else vec(3, 4)).y }",
       4.0f},
      // what lies below stays intact
      {"func f(): float { val p = 1000.0\n"
       " val y = make_transform().position.y\n val q = 2000.0\n"
       " return p + q + y }",
       3002.0f},
      {"func f(): float {"
       " return add(vec(1, 2), make_transform().position.z) }",
       6.0f},
      // unused fields are popped completely
      {"func f(): float { var i = 0\n while (i < 2000) {\n"
       " make_transform().rotation\n val a = vec(1, 2)\n a.y\n i++ }\n"
       " return 1.0 }",
       1.0f},
  });
}

TEST(FieldRun, WritesOnlyTheTargetSlots)
{
  const std::string l_Digits =
      " return q.x * 1000.0 + q.y * 100.0 + q.z * 10.0 + q.w }";
  // a transform t from make_transform, then the given statements
  const std::string l_Start =
      "func f(): float { var t: Transform\n t = make_transform()\n";

  const std::string l_Rotation =
      l_Start + " t.rotation.y = 9.0\n val q = t.rotation\n" + l_Digits;
  const std::string l_Neighbours =
      l_Start + " t.position.x = 9.0\n t.position.z = 9.0\n"
                " val q = t.rotation\n" +
      l_Digits;
  const std::string l_Whole =
      l_Start + " var u: Transform\n u.rotation = t.rotation\n"
                " val q = u.rotation\n" +
      l_Digits;

  expect_floats({
      {"func f(): float { var a = vec(1, 2)\n a.x = 5.0\n"
       " return code(a) }",
       52.0f},
      {"func f(): float { var a = vec(1, 2)\n a.y = 5\n"
       " return code(a) }",
       15.0f},
      {"func f(): float { var a = vec(1, 2)\n a.y += 5.0\n"
       " return code(a) }",
       17.0f},
      {"func f(): float { var a = vec(1, 2)\n a.x++\n a.y--\n"
       " return code(a) }",
       21.0f},
      // the value of each form
      {"func f(): float { var a = vec(1, 2)\n return a.x = 7.0 }",
       7.0f},
      {"func f(): float { var a = vec(1, 2)\n return a.y += 1.0 }",
       3.0f},
      {"func f(): float { var a = vec(1, 2)\n val b = a.x++\n"
       " return b * 10.0 + a.x }",
       12.0f},
      {"func f(): float { var a = vec(1, 2)\n val b = ++a.x\n"
       " return b * 10.0 + a.x }",
       22.0f},
      // a copy does not follow
      {"func f(): float { var a = vec(1, 2)\n val b = a\n a.x = 9.0\n"
       " return code(b) * 100.0 + code(a) }",
       1292.0f},
      // neighbouring locals stay intact
      {"func f(): float { val p = 1000.0\n var a = vec(1, 2)\n"
       " val q = 2000.0\n a.x = 3.0\n a.y = 4.0\n"
       " return p + q + code(a) }",
       3034.0f},
      {l_Rotation.c_str(), 4967.0f},
      {l_Neighbours.c_str(), 4567.0f},
      {l_Whole.c_str(), 4567.0f},
  });
}

// ------------------------------------------------------------ fields

TEST(FieldChecker, AcceptedAndRejected)
{
  const DiagnosticCase l_Cases[] = {
      {"func f(v: Vector2): float { return v.x + v.y }", {}},
      {"func f(t: Transform): float { return t.rotation.w }", {}},
      {"func f(t: Transform): int { return t.layer }", {}},
      // a field can be a struct itself
      {"func f(t: Transform) { val p: Vector3 = t.position }", {}},
      // the object does not have to be a variable
      {"func f(): float { return make(1, 2).y }", {}},

      {"func f(v: Vector2): int { return v.x }",
       {{DC::TypeMismatch, 1}}},
      {"func f(v: Vector2) { val a = v.z }", {{DC::UnknownName, 1}}},
      {"func f() { val a = 5\n val b = a.x }",
       {{DC::UnknownName, 2}}},
      // one mistake, one error
      {"func f() { val a = missing.x.y }", {{DC::UnknownName, 1}}},
      {"func f(t: Transform) { val a = t.nope.x }",
       {{DC::UnknownName, 1}}},

      {"func f(v: Vector2) { if (v.x) {} }", {{DC::TypeMismatch, 1}}},
      // writing needs a mutable variable at the start of the chain
      {"func f() { var v: Vector2\n v.x = 1.0\n v.y += 2\n v.x++ }", {}},
      {"func f() { var t: Transform\n t.rotation.w = 1.0\n"
       " t.layer += 1 }",
       {}},
      {"func f() { val v: Vector2\n v.x = 1.0 }",
       {{DC::ImmutableAssign, 2}}},
      {"func f() { val v: Vector2\n v.x += 1.0 }",
       {{DC::ImmutableAssign, 2}}},
      {"func f() { val v: Vector2\n v.x++ }",
       {{DC::ImmutableAssign, 2}}},
      {"func f(v: Vector2) { v.x = 1.0 }", {{DC::ImmutableAssign, 1}}},
      {"func f() { make(1, 2).x = 1.0 }", {{DC::NotAssignable, 1}}},
      {"func f() { make(1, 2).x++ }", {{DC::NotAssignable, 1}}},
      {"func f() { var v: Vector2\n v.x = true }",
       {{DC::TypeMismatch, 2}}},
      {"func f() { var t: Transform\n t.layer = 1.5 }",
       {{DC::TypeMismatch, 2}}},
      {"func f() { var t: Transform\n t.position++ }",
       {{DC::OperatorNotDefined, 2}}},
      {"func f() { var v: Vector2\n v.z = 1.0 }",
       {{DC::UnknownName, 2}}},

      // methods come later
      {"func f(v: Vector2) { v.x() }", {{DC::NotCallable, 1}}},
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

// What the compiler reads to find a field
TEST(FieldChecker, OffsetsAreRecorded)
{
  Checked l_Checked;
  register_structs(l_Checked.environment);
  check_file(l_Checked,
             "func a(t: Transform): int { return t.layer }\n"
             "func b(t: Transform): float { return t.rotation.w }");
  ASSERT_TRUE(l_Checked.ok);

  const Lode::NodeId l_Layer = return_value(l_Checked, 0, 0);
  EXPECT_EQ(l_Checked.result.node_field_offsets[l_Layer.index], 7u);

  // each step has its own offset, relative to its object
  const Lode::NodeId l_W = return_value(l_Checked, 1, 0);
  const Lode::NodeId l_Rotation =
      l_Checked.ast.get(l_W).as<Lode::MemberExpr>().object;
  EXPECT_EQ(l_Checked.result.node_field_offsets[l_W.index], 3u);
  EXPECT_EQ(l_Checked.result.node_field_offsets[l_Rotation.index], 3u);
}