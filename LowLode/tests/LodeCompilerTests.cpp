#include "LodeCheckerTestUtil.h"

#include "LodeChunk.h"
#include "LodeCompiler.h"
#include "LodeVm.h"

// A checked file plus what compiling it produced
struct Compiled
{
  Checked checked;
  Lode::Vm vm;
  Low::Util::List<Lode::Diagnostic> diagnostics;
  Lode::CompileResult result;
  bool ok = false;
};

// Chunks that are already in the VM when compiling starts
static void compile_file(Compiled &p_Compiled,
                         const Low::Util::String &p_Code,
                         const u32 p_PreloadedChunks = 0)
{
  check_file(p_Compiled.checked, p_Code);
  EXPECT_TRUE(p_Compiled.checked.ok);

  for (u32 i = 0; i < p_PreloadedChunks; ++i) {
    p_Compiled.vm.chunks.push_back(Lode::Chunk());
  }

  p_Compiled.ok = Lode::compile(
      p_Compiled.checked.code, p_Compiled.checked.ast,
      p_Compiled.checked.result, p_Compiled.vm, p_Compiled.diagnostics,
      p_Compiled.result);
}

// The chunk of the n-th top-level function
static const Lode::Chunk &item_chunk(const Compiled &p_Compiled,
                                     const u32 p_Index)
{
  return p_Compiled.vm.chunks
      [p_Compiled.result.first_chunk +
       item_function(p_Compiled.checked, p_Index).index];
}

static Low::Util::String disassembled(const Lode::Chunk &p_Chunk)
{
  Low::Util::StringBuilder l_Out;
  Lode::disassemble(p_Chunk, l_Out);
  return Low::Util::String(l_Out.get().c_str());
}

TEST(CompilerSkeleton, EmptyVoidFunctionIsJustAReturn)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f() {}");

  EXPECT_TRUE(l_Compiled.ok);
  EXPECT_TRUE(l_Compiled.diagnostics.empty());
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);

  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);
  EXPECT_EQ(l_Chunk.param_slots, 0u);
  EXPECT_EQ(l_Chunk.local_slots, 0u);
  EXPECT_EQ(l_Chunk.return_slots, 0u);
  EXPECT_STREQ(disassembled(l_Chunk).c_str(), "00000  Return\n");
}

TEST(CompilerSkeleton, ParametersAndReturnTypeSetTheSlotCounts)
{
  Compiled l_Compiled;
  compile_file(l_Compiled,
               "func add(a: int, b: int): int { return a + b }");

  ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);

  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);
  EXPECT_EQ(l_Chunk.param_slots, 2u);
  // parameters are locals too, nothing else is declared
  EXPECT_EQ(l_Chunk.local_slots, 2u);
  EXPECT_EQ(l_Chunk.return_slots, 1u);
}

TEST(CompilerSkeleton, VoidFunctionWithParametersHasNoReturnSlot)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f(a: int, b: bool) {}");

  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);
  EXPECT_EQ(l_Chunk.param_slots, 2u);
  EXPECT_EQ(l_Chunk.return_slots, 0u);
}

TEST(CompilerSkeleton, OneChunkPerFunctionInDeclarationOrder)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func a(x: int) {}\n"
                           "func b() {}\n"
                           "func c(x: int, y: int, z: bool) {}");

  EXPECT_TRUE(l_Compiled.ok);
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 3u);

  EXPECT_EQ(item_chunk(l_Compiled, 0).param_slots, 1u);
  EXPECT_EQ(item_chunk(l_Compiled, 1).param_slots, 0u);
  EXPECT_EQ(item_chunk(l_Compiled, 2).param_slots, 3u);

  // a function's chunk is first_chunk plus its FunctionId
  EXPECT_EQ(l_Compiled.result.first_chunk, 0u);
  for (u32 i = 0; i < 3; ++i) {
    EXPECT_EQ(&item_chunk(l_Compiled, i),
              &l_Compiled.vm.chunks[item_function(l_Compiled.checked, i)
                                        .index]);
  }
}

TEST(CompilerSkeleton, ChunksStartAfterWhatTheVmAlreadyHolds)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func a(x: int) {}\nfunc b() {}", 2);

  EXPECT_TRUE(l_Compiled.ok);
  EXPECT_EQ(l_Compiled.result.first_chunk, 2u);
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 4u);

  // the two old ones are untouched, ours follow them
  EXPECT_EQ(l_Compiled.vm.chunks[0].code.size(), 0u);
  EXPECT_EQ(l_Compiled.vm.chunks[1].code.size(), 0u);
  EXPECT_EQ(l_Compiled.vm.chunks[2].param_slots, 1u);
  EXPECT_EQ(l_Compiled.vm.chunks[3].param_slots, 0u);
  EXPECT_EQ(&item_chunk(l_Compiled, 1), &l_Compiled.vm.chunks[3]);
}

TEST(CompilerSkeleton, ForwardDeclaredFunctionsKeepTheirOwnChunk)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func main(): int { return add(1, 2) }\n"
                           "func add(a: int, b: int): int { return a }");

  EXPECT_TRUE(l_Compiled.ok);
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 2u);

  EXPECT_EQ(item_chunk(l_Compiled, 0).param_slots, 0u);
  EXPECT_EQ(item_chunk(l_Compiled, 1).param_slots, 2u);
}

TEST(CompilerSkeleton, InstructionsCarryTheFunctionsPosition)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func a() {}\n"
                           "func b() {}");

  const Lode::Chunk &l_A = item_chunk(l_Compiled, 0);
  const Lode::Chunk &l_B = item_chunk(l_Compiled, 1);

  ASSERT_FALSE(l_A.infos.empty());
  ASSERT_FALSE(l_B.infos.empty());
  EXPECT_EQ(l_A.infos[0].line, 1u);
  EXPECT_EQ(l_A.infos[0].col, 1u);
  EXPECT_EQ(l_B.infos[0].line, 2u);
  EXPECT_EQ(l_B.infos[0].col, 1u);
}

TEST(CompilerSkeleton, FileLevelValIsNotSupported)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "val x = 1\n"
                           "func f() {}");

  EXPECT_FALSE(l_Compiled.ok);
  ASSERT_EQ(l_Compiled.diagnostics.size(), 1u);

  const Lode::Diagnostic &l_Diagnostic = l_Compiled.diagnostics[0];
  EXPECT_EQ(l_Diagnostic.code, DC::Unsupported);
  EXPECT_EQ(l_Diagnostic.reporter, Lode::DiagnosticReporter::Codegen);
  EXPECT_EQ(l_Diagnostic.line, 1u);
  EXPECT_EQ(l_Diagnostic.col, 1u);

  // the function next to it is still compiled
  EXPECT_EQ(l_Compiled.vm.chunks.size(), 1u);
}

TEST(CompilerSkeleton, SnippetFunction)
{
  Compiled l_Compiled;
  check_snippet(l_Compiled.checked, "func f(a: int): int { return a }");
  ASSERT_TRUE(l_Compiled.checked.ok);

  l_Compiled.ok = Lode::compile(
      l_Compiled.checked.code, l_Compiled.checked.ast,
      l_Compiled.checked.result, l_Compiled.vm, l_Compiled.diagnostics,
      l_Compiled.result);

  EXPECT_TRUE(l_Compiled.ok);
  ASSERT_EQ(l_Compiled.vm.chunks.size(), 1u);
  EXPECT_EQ(l_Compiled.vm.chunks[0].param_slots, 1u);
  EXPECT_EQ(l_Compiled.vm.chunks[0].return_slots, 1u);
}

// ------------------------------------------------------------ the bytecode

TEST(CompilerCode, Disassembly)
{
  struct Row
  {
    const char *source;
    // which top-level function to look at
    u32 item;
    const char *expected;
  };

  const Row l_Rows[] = {
      // identifiers are parameter slots, the explicit and the implicit return
      {"func add(a: int, b: int): int { return a + b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  AddInt\n"
       "00007  Return\n"
       "00008  Return\n"},

      // literals become constants
      {"func f(): int { return 2 + 3 }", 0,
       "00000  PushConst 0  ; 2\n"
       "00003  PushConst 1  ; 3\n"
       "00006  AddInt\n"
       "00007  Return\n"
       "00008  Return\n"},

      // precedence is already in the tree: the product comes first
      {"func f(): int { return 1 + 2 * 3 }", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  PushConst 1  ; 2\n"
       "00006  PushConst 2  ; 3\n"
       "00009  MulInt\n"
       "00010  AddInt\n"
       "00011  Return\n"
       "00012  Return\n"},

      {"func f(a: int, b: int): int { return a - b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  SubInt\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): int { return a / b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  DivInt\n"
       "00007  Return\n"
       "00008  Return\n"},

      {"func f(a: int): int { return -a }", 0,
       "00000  LoadLocal 0\n"
       "00003  NegInt\n"
       "00004  Return\n"
       "00005  Return\n"},
      {"func f(a: int): bool { return !a }", 0,
       "00000  LoadLocal 0\n"
       "00003  Not\n"
       "00004  Return\n"
       "00005  Return\n"},

      // a void function has just the implicit return, a bare return is one more
      {"func f() { return }", 0,
       "00000  Return\n"
       "00001  Return\n"},

      // locals follow the parameters, and the initializer comes before the store
      {"func f(a: int): int {\n"
       "  val x = a + 1\n"
       "  val y = x * 2\n"
       "  return y\n"
       "}",
       0,
       "00000  LoadLocal 0\n"
       "00003  PushConst 0  ; 1\n"
       "00006  AddInt\n"
       "00007  StoreLocal 1\n"
       "00010  LoadLocal 1\n"
       "00013  PushConst 1  ; 2\n"
       "00016  MulInt\n"
       "00017  StoreLocal 2\n"
       "00020  LoadLocal 2\n"
       "00023  Return\n"
       "00024  Return\n"},

      // no initializer: the default is written
      {"func f() {\n"
       "  var hp: int\n"
       "}",
       0,
       "00000  PushConst 0  ; 0\n"
       "00003  StoreLocal 0\n"
       "00006  Return\n"},

      // the initializer still sees the outer x, the use after it sees the new one
      {"func f(x: int): int {\n"
       "  val x = x + 1\n"
       "  return x\n"
       "}",
       0,
       "00000  LoadLocal 0\n"
       "00003  PushConst 0  ; 1\n"
       "00006  AddInt\n"
       "00007  StoreLocal 1\n"
       "00010  LoadLocal 1\n"
       "00013  Return\n"
       "00014  Return\n"},

      // arguments in order, then the call with the chunk of the callee
      {"func add(a: int, b: int): int { return a + b }\n"
       "func main(): int { return add(1, 2) }",
       1,
       "00000  PushConst 0  ; 1\n"
       "00003  PushConst 1  ; 2\n"
       "00006  Call 0\n"
       "00009  Return\n"
       "00010  Return\n"},

      // a function declared later has the later chunk
      {"func main(): int { return add(1, 2) }\n"
       "func add(a: int, b: int): int { return a + b }",
       0,
       "00000  PushConst 0  ; 1\n"
       "00003  PushConst 1  ; 2\n"
       "00006  Call 1\n"
       "00009  Return\n"
       "00010  Return\n"},

      // a call that returns nothing leaves nothing to pop
      {"func hello(a: int) {}\n"
       "func main() { hello(5) }",
       1,
       "00000  PushConst 0  ; 5\n"
       "00003  Call 0\n"
       "00006  Return\n"},

      // a call that returns a value used as a statement is popped
      {"func one(): int { return 1 }\n"
       "func main() { one() }",
       1,
       "00000  Call 0\n"
       "00003  Pop\n"
       "00004  Return\n"},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    Compiled l_Compiled;
    compile_file(l_Compiled, i_Row.source);

    EXPECT_TRUE(l_Compiled.ok);
    EXPECT_TRUE(l_Compiled.diagnostics.empty());
    EXPECT_STREQ(disassembled(item_chunk(l_Compiled, i_Row.item)).c_str(),
                 i_Row.expected);
  }
}

TEST(CompilerCode, CallUsesFirstChunkOfAVmThatAlreadyHasChunks)
{
  Compiled l_Compiled;
  compile_file(l_Compiled,
               "func main(): int { return add(1, 2) }\n"
               "func add(a: int, b: int): int { return a + b }",
               2);

  // add is our second function, so chunk 2 + 1
  EXPECT_STREQ(disassembled(item_chunk(l_Compiled, 0)).c_str(),
               "00000  PushConst 0  ; 1\n"
               "00003  PushConst 1  ; 2\n"
               "00006  Call 3\n"
               "00009  Return\n"
               "00010  Return\n");
}

TEST(CompilerCode, SlotCountsGrowWithLocals)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f(a: int): int {\n"
                           "  val x = a + 1\n"
                           "  val y = x * 2\n"
                           "  return y\n"
                           "}");

  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);
  EXPECT_EQ(l_Chunk.param_slots, 1u);
  EXPECT_EQ(l_Chunk.local_slots, 3u);
  EXPECT_EQ(l_Chunk.return_slots, 1u);
}

TEST(CompilerCode, InstructionsCarryTheirNodesPosition)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f(a: int): int {\n"
                           "  return a\n"
                           "}");

  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);

  // LoadLocal on the name, the explicit Return on the statement,
  // the implicit Return on the function
  ASSERT_EQ(l_Chunk.infos.size(), 3u);
  EXPECT_EQ(l_Chunk.infos[0].start_offset, 0u);
  EXPECT_EQ(l_Chunk.infos[0].line, 2u);
  EXPECT_EQ(l_Chunk.infos[0].col, 10u);
  EXPECT_EQ(l_Chunk.infos[1].start_offset, 3u);
  EXPECT_EQ(l_Chunk.infos[1].line, 2u);
  EXPECT_EQ(l_Chunk.infos[1].col, 3u);
  EXPECT_EQ(l_Chunk.infos[2].start_offset, 4u);
  EXPECT_EQ(l_Chunk.infos[2].line, 1u);
  EXPECT_EQ(l_Chunk.infos[2].col, 1u);
}

// ------------------------------------------------------------ running it

// Runs the int function with this name; its result is in fiber.stack[0] afterwards
static Lode::RunResult run_function(Compiled &p_Compiled,
                                    const char *p_Name,
                                    const Low::Util::List<i32> &p_Args,
                                    Lode::Fiber &p_Fiber)
{
  Low::Util::List<Lode::TypeId> l_ArgTypes;

  for (const i32 i_Arg : p_Args) {
    l_ArgTypes.push_back(Lode::g_TypeInt);
    p_Fiber.push_stack(static_cast<u64>(static_cast<u32>(i_Arg)));
  }

  const Lode::NameId l_Name = p_Compiled.checked.names.insert(p_Name);
  const Lode::FunctionId l_Id =
      p_Compiled.checked.result.symbols.find_function(l_Name, l_ArgTypes);
  EXPECT_TRUE(l_Id.is_valid());

  EXPECT_TRUE(p_Compiled.vm.push_frame(
      p_Fiber, p_Compiled.result.first_chunk + l_Id.index));

  return p_Compiled.vm.run(p_Fiber);
}

TEST(CompilerRun, Results)
{
  struct Row
  {
    const char *source;
    const char *function;
    Low::Util::List<i32> args;
    i32 expected;
  };

  const Row l_Rows[] = {
      {"func add(a: int, b: int): int { return a + b }", "add",
       {21, 21}, 42},

      // operators
      {"func f(): int { return 1 + 2 * 3 }", "f", {}, 7},
      {"func f(): int { return (1 + 2) * 3 }", "f", {}, 9},
      {"func f(a: int): int { return -a + 8 }", "f", {5}, 3},
      {"func f(a: int, b: int): int { return a - b }", "f", {10, 4}, 6},
      {"func f(a: int, b: int): int { return a / b }", "f", {-7, 2}, -3},
      {"func f(a: int, b: int): int { return a * b }", "f", {-3, 4}, -12},
      {"func f(a: int): bool { return !a }", "f", {0}, 1},
      {"func f(a: int): bool { return !a }", "f", {7}, 0},
      {"func f(a: int): bool { return !!a }", "f", {7}, 1},

      // locals, defaults and shadowing
      {"func f(a: int): int {\n  val x = a + 1\n  val y = x * 2\n"
       "  return y\n}",
       "f", {5}, 12},
      {"func f(): int {\n  var x: int\n  return x\n}", "f", {}, 0},
      {"func f(x: int): int {\n  val x = x + 1\n  return x\n}", "f", {4},
       5},

      // the first return wins
      {"func f(): int {\n  return 1\n  return 2\n}", "f", {}, 1},

      // calls
      {"func main(): int { return add(40, 2) }\n"
       "func add(a: int, b: int): int { return a + b }",
       "main", {}, 42},
      {"func sub(a: int, b: int): int { return a - b }\n"
       "func main(): int { return sub(7, 2) }",
       "main", {}, 5},
      {"func add(a: int, b: int): int { return a + b }\n"
       "func main(): int { return add(add(1, 2), add(3, 4)) }",
       "main", {}, 10},
      {"func inc(a: int): int {\n  val r = a + 1\n  return r\n}\n"
       "func main(): int {\n  val x = inc(1)\n  val y = inc(x)\n"
       "  return y\n}",
       "main", {}, 3},
      {"func f(a: int): int { return g(a) + 1 }\n"
       "func g(a: int): int { return a * 2 }",
       "f", {5}, 11},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.source);

    Compiled l_Compiled;
    compile_file(l_Compiled, i_Row.source);
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_function(l_Compiled, i_Row.function, i_Row.args, l_Fiber),
              Lode::RunResult::Ok);

    // exactly the result is left, nothing else on the stack
    EXPECT_EQ(l_Fiber.stack_ptr, 1);
    EXPECT_EQ(static_cast<i32>(l_Fiber.stack[0]), i_Row.expected);
  }
}

TEST(CompilerRun, StatementCallsLeaveTheStackBalanced)
{
  // one() returns a value that is thrown away, nop() returns nothing
  Compiled l_Compiled;
  compile_file(l_Compiled, "func one(): int { return 1 }\n"
                           "func nop(a: int) {}\n"
                           "func main(): int {\n"
                           "  one()\n"
                           "  nop(3)\n"
                           "  one()\n"
                           "  return 9\n"
                           "}");
  ASSERT_TRUE(l_Compiled.ok);

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_function(l_Compiled, "main", {}, l_Fiber),
            Lode::RunResult::Ok);
  EXPECT_EQ(l_Fiber.stack_ptr, 1);
  EXPECT_EQ(static_cast<i32>(l_Fiber.stack[0]), 9);
}

TEST(CompilerRun, VoidFunctionLeavesNothing)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f(a: int) { return }");
  ASSERT_TRUE(l_Compiled.ok);

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_function(l_Compiled, "f", {1}, l_Fiber),
            Lode::RunResult::Ok);
  EXPECT_EQ(l_Fiber.stack_ptr, 0);
}

TEST(CompilerRun, DivisionByZeroStopsTheFiberWithTheChunkAndOffset)
{
  Compiled l_Compiled;
  compile_file(l_Compiled, "func f(a: int, b: int): int { return a / b }");
  ASSERT_TRUE(l_Compiled.ok);

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_function(l_Compiled, "f", {1, 0}, l_Fiber),
            Lode::RunResult::Error);
  EXPECT_EQ(l_Fiber.error.kind, Lode::ErrorKind::DivideByZero);
  EXPECT_EQ(l_Fiber.error.chunk_index, 0u);
  // two LoadLocal of three bytes come first
  EXPECT_EQ(l_Fiber.error.instruction_offset, 6u);

  // and the chunk can say where in the source that was
  const Lode::Chunk &l_Chunk = item_chunk(l_Compiled, 0);
  u32 l_Line = 0;
  for (const Lode::Chunk::InstInfo &i_Info : l_Chunk.infos) {
    if (i_Info.start_offset <= l_Fiber.error.instruction_offset) {
      l_Line = i_Info.line;
    }
  }
  EXPECT_EQ(l_Line, 1u);
}

TEST(CompilerRun, CallsWorkWhenTheVmAlreadyHoldsChunks)
{
  Compiled l_Compiled;
  compile_file(l_Compiled,
               "func main(): int { return add(40, 2) }\n"
               "func add(a: int, b: int): int { return a + b }",
               3);
  ASSERT_TRUE(l_Compiled.ok);

  Lode::Fiber l_Fiber;
  EXPECT_EQ(run_function(l_Compiled, "main", {}, l_Fiber),
            Lode::RunResult::Ok);
  EXPECT_EQ(static_cast<i32>(l_Fiber.stack[0]), 42);
}
