#include "LodeCheckerTestUtil.h"

#include "LodeChunk.h"
#include "LodeCompiler.h"
#include "LodeVm.h"

// Native functions: registering them, type checking and running calls.

static u32 g_TickCount = 0;

static u64 int_to_slot(const i32 p_Value)
{
  return static_cast<u64>(static_cast<u32>(p_Value));
}

static i32 slot_to_int(const u64 p_Slot)
{
  return static_cast<i32>(static_cast<u32>(p_Slot));
}

static void native_abs_float(Lode::NativeContext &p_Context)
{
  const float l_Value = Lode::slot_to_float(p_Context.read_arg_slot(0));
  p_Context.write_return_slot(
      0, Lode::float_to_slot(l_Value < 0.0f ? -l_Value : l_Value));
}

static void native_abs_int(Lode::NativeContext &p_Context)
{
  const i32 l_Value = slot_to_int(p_Context.read_arg_slot(0));
  p_Context.write_return_slot(
      0, int_to_slot(l_Value < 0 ? -l_Value : l_Value));
}

static void native_mix(Lode::NativeContext &p_Context)
{
  const float l_From = Lode::slot_to_float(p_Context.read_arg_slot(0));
  const float l_To = Lode::slot_to_float(p_Context.read_arg_slot(1));
  const float l_Alpha = Lode::slot_to_float(p_Context.read_arg_slot(2));
  p_Context.write_return_slot(
      0, Lode::float_to_slot(l_From + (l_To - l_From) * l_Alpha));
}

// Not symmetric, so swapped arguments are noticed
static void native_sub(Lode::NativeContext &p_Context)
{
  p_Context.write_return_slot(
      0, int_to_slot(slot_to_int(p_Context.read_arg_slot(0)) -
                     slot_to_int(p_Context.read_arg_slot(1))));
}

static void native_tick(Lode::NativeContext &p_Context)
{
  ++g_TickCount;
}

static void native_fail(Lode::NativeContext &p_Context)
{
  p_Context.raise_error();
}

static void register_test_natives(Lode::Environment &p_Environment)
{
  p_Environment.add_function("abs", {Lode::g_TypeFloat},
                             Lode::g_TypeFloat, &native_abs_float);
  p_Environment.add_function("abs", {Lode::g_TypeInt}, Lode::g_TypeInt,
                             &native_abs_int);
  p_Environment.add_function(
      "mix", {Lode::g_TypeFloat, Lode::g_TypeFloat, Lode::g_TypeFloat},
      Lode::g_TypeFloat, &native_mix);
  p_Environment.add_function("tick", {}, Lode::g_TypeVoid,
                             &native_tick);
  p_Environment.add_function("sub", {Lode::g_TypeInt, Lode::g_TypeInt},
                             Lode::g_TypeInt, &native_sub);
  p_Environment.add_function("fail", {}, Lode::g_TypeVoid,
                             &native_fail);
}

// ------------------------------------------------------------ registering

TEST(Environment, AddFunctionFillsTheEntry)
{
  Lode::Environment l_Environment;
  register_test_natives(l_Environment);

  ASSERT_EQ(l_Environment.functions.size(), 6u);

  const Lode::NativeEntry &l_Mix = l_Environment.functions[2];
  EXPECT_STREQ(l_Mix.function.name.c_str(), "mix");
  EXPECT_EQ(l_Mix.function.fn, &native_mix);
  EXPECT_EQ(l_Mix.function.param_slots, 3u);
  EXPECT_EQ(l_Mix.function.return_slots, 1u);
  EXPECT_EQ(l_Mix.parameters.size(), 3u);
  EXPECT_EQ(l_Mix.return_type, Lode::g_TypeFloat);

  const Lode::NativeEntry &l_Tick = l_Environment.functions[3];
  EXPECT_EQ(l_Tick.function.param_slots, 0u);
  EXPECT_EQ(l_Tick.function.return_slots, 0u);
}

// ------------------------------------------------------------ checker

TEST(EnvironmentChecker, CallsToNatives)
{
  const DiagnosticCase l_Cases[] = {
      {"func f(): float { return abs(-2.0) }", {}},
      {"func f(): int { return abs(-2) }", {}},
      // int arguments convert like they do for script functions
      {"func f(): float { return mix(0, 10, 0.5) }", {}},
      {"func f() { tick() }", {}},
      // a script function can add an overload
      {"func abs(a: bool): int { return 1 }\n"
       "func f(): int { return abs(true) + abs(1) }",
       {}},

      {"func f(): int { return abs(-2.0) }", {{DC::TypeMismatch, 1}}},
      {"func f() { abs(true) }", {{DC::NoMatchingFunction, 1}}},
      {"func f() { val a = tick() }", {{DC::VoidValue, 1}}},
      {"func f() { missing(1) }", {{DC::UnknownName, 1}}},
      {"func abs(a: float): float { return a }",
       {{DC::DuplicateFunction, 1}}},
  };

  for (const DiagnosticCase &i_Case : l_Cases) {
    SCOPED_TRACE(i_Case.source.c_str());

    Checked l_Checked;
    register_test_natives(l_Checked.environment);
    check_file(l_Checked, i_Case.source);

    EXPECT_EQ(l_Checked.ok, i_Case.expected.empty());
    ASSERT_EQ(l_Checked.diagnostics.size(), i_Case.expected.size());

    for (u32 i = 0; i < i_Case.expected.size(); ++i) {
      EXPECT_EQ(l_Checked.diagnostics[i].code, i_Case.expected[i].code);
      EXPECT_EQ(l_Checked.diagnostics[i].line, i_Case.expected[i].line);
    }
  }
}

// ------------------------------------------------------------ running it

struct NativeCompiled
{
  Checked checked;
  Lode::Vm vm;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::CompileResult result;
  bool ok = false;
};

static void compile_with_natives(NativeCompiled &p_Compiled,
                                 const Low::Util::String &p_Code)
{
  register_test_natives(p_Compiled.checked.environment);
  check_file(p_Compiled.checked, p_Code);
  EXPECT_TRUE(p_Compiled.checked.ok);

  p_Compiled.ok = Lode::compile(
      p_Compiled.checked.environment, p_Compiled.checked.code,
      p_Compiled.checked.ast, p_Compiled.checked.result, p_Compiled.vm,
      p_Compiled.diagnostics, p_Compiled.result);
}

// Runs "f", which takes no parameters
static Lode::RunResult run_native_f(NativeCompiled &p_Compiled,
                                    Lode::Fiber &p_Fiber)
{
  const Lode::NameId l_Name = p_Compiled.checked.names.insert("f");
  const Lode::FunctionId l_Id =
      p_Compiled.checked.result.symbols.find_function(l_Name, {});
  EXPECT_TRUE(l_Id.is_valid());

  EXPECT_TRUE(p_Compiled.vm.push_frame(
      p_Fiber,
      p_Compiled.result.first_chunk +
          p_Compiled.checked.result.symbols.get_function(l_Id)
              .target_index));

  return p_Compiled.vm.run(p_Fiber);
}

struct IntRow
{
  const char *source;
  i32 expected;
};

static const IntRow g_IntRows[] = {
    {"func f(): int { return abs(-7) }", 7},
    {"func f(): int { return sub(10, 3) }", 7},
    // around locals, temporaries and nested calls
    {"func f(): int { val a = 100\n"
     " return a + sub(10, abs(-3)) * 2 }",
     114},
    // script functions are numbered on their own
    {"func g(x: int): int { return abs(x) }\n"
     "func f(): int { return g(-4) + g(5) }",
     9},
    {"func abs(a: bool): int { return 42 }\n"
     "func f(): int { return abs(true) + abs(-1) }",
     43},
};

TEST(EnvironmentRun, IntResults)
{
  for (const IntRow &i_Row : g_IntRows) {
    SCOPED_TRACE(i_Row.source);

    NativeCompiled l_Compiled;
    compile_with_natives(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_native_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(slot_to_int(l_Fiber.stack[0]), i_Row.expected);
  }
}

// The VM may already hold natives and chunks from an earlier compile
TEST(EnvironmentRun, VmThatIsNotEmpty)
{
  for (const IntRow &i_Row : g_IntRows) {
    SCOPED_TRACE(i_Row.source);

    NativeCompiled l_Compiled;
    Lode::NativeFunction l_Other;
    l_Other.name = "other";
    l_Other.fn = &native_fail;
    l_Compiled.vm.natives.push_back(l_Other);
    l_Compiled.vm.chunks.push_back(Lode::Chunk());

    compile_with_natives(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_native_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(slot_to_int(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(EnvironmentRun, FloatArgumentsAndResults)
{
  struct Row
  {
    const char *source;
    float expected;
  };

  const Row l_Rows[] = {
      {"func f(): float { return abs(-2.5) }", 2.5f},
      {"func f(): float { return mix(10.0, 20.0, 0.25) }", 12.5f},
      // the int arguments are converted before the call
      {"func f(): float { return mix(10, 20, 0.5) }", 15.0f},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    NativeCompiled l_Compiled;
    compile_with_natives(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_native_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
    ASSERT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(Lode::slot_to_float(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(EnvironmentRun, VoidNativeLeavesNothingBehind)
{
  NativeCompiled l_Compiled;
  compile_with_natives(l_Compiled, "func f() { tick()\n tick() }");
  ASSERT_TRUE(l_Compiled.ok);

  g_TickCount = 0;

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_native_f(l_Compiled, l_Fiber), Lode::RunResult::Ok);
  EXPECT_EQ(l_Fiber.stack_ptr, 0);
  EXPECT_EQ(g_TickCount, 2u);
}

TEST(EnvironmentRun, NativeErrorStopsTheFiber)
{
  NativeCompiled l_Compiled;
  compile_with_natives(l_Compiled, "func f() { fail()\n tick() }");
  ASSERT_TRUE(l_Compiled.ok);

  g_TickCount = 0;

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_native_f(l_Compiled, l_Fiber), Lode::RunResult::Error);
  EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::Native);
  EXPECT_EQ(g_TickCount, 0u);
}
