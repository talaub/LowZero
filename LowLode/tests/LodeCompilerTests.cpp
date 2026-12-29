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
      p_Compiled.checked.environment, p_Compiled.checked.code,
      p_Compiled.checked.ast,
      p_Compiled.checked.result, p_Compiled.vm, p_Compiled.diagnostics,
      p_Compiled.result);
}

// The chunk of the n-th top-level function
static const Lode::Chunk &item_chunk(const Compiled &p_Compiled,
                                     const u32 p_Index)
{
  return p_Compiled.vm.chunks
      [p_Compiled.result.first_chunk +
       p_Compiled.checked.result.symbols
           .get_function(item_function(p_Compiled.checked, p_Index))
           .target_index];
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
      l_Compiled.checked.environment, l_Compiled.checked.code,
      l_Compiled.checked.ast,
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

      // bool literals are the constants 1 and 0
      {"func f(): bool { return true }", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  Return\n"
       "00004  Return\n"},
      {"func f(): bool { return false }", 0,
       "00000  PushConst 0  ; 0\n"
       "00003  Return\n"
       "00004  Return\n"},
      {"func f(): bool { return !true }", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  Not\n"
       "00004  Return\n"
       "00005  Return\n"},
      {"func f(): bool {\n"
       "  val ok = true\n"
       "  return !ok\n"
       "}",
       0,
       "00000  PushConst 0  ; 1\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  Not\n"
       "00010  Return\n"
       "00011  Return\n"},

      // each comparison has its own instruction
      {"func f(a: int, b: int): bool { return a < b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  LessInt\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): bool { return a <= b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  LessEqInt\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): bool { return a > b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  GreaterInt\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): bool { return a >= b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  GreaterEqInt\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): bool { return a == b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  EqSlot\n"
       "00007  Return\n"
       "00008  Return\n"},
      {"func f(a: int, b: int): bool { return a != b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  NEqSlot\n"
       "00007  Return\n"
       "00008  Return\n"},
      // bools use the same slot instructions
      {"func f(a: bool, b: bool): bool { return a == b }", 0,
       "00000  LoadLocal 0\n"
       "00003  LoadLocal 1\n"
       "00006  EqSlot\n"
       "00007  Return\n"
       "00008  Return\n"},

      // arithmetic is computed before the comparison
      {"func f(): bool { return 1 + 2 == 3 }", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  PushConst 1  ; 2\n"
       "00006  AddInt\n"
       "00007  PushConst 2  ; 3\n"
       "00010  EqSlot\n"
       "00011  Return\n"
       "00012  Return\n"},

      // if with else: JumpZero skips the then-branch, Jump skips the else-branch
      {"func f(a: int): int { if (a) { return 1 } else { return 2 } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 7  ; 00013\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Return\n"
       "00010  Jump 4  ; 00017\n"
       "00013  PushConst 1  ; 2\n"
       "00016  Return\n"
       "00017  Return\n"},

      // without else the condition jumps straight past the then-branch
      {"func f(a: int): int { if (a) { return 1 } return 2 }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 4  ; 00010\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Return\n"
       "00010  PushConst 1  ; 2\n"
       "00013  Return\n"
       "00014  Return\n"},

      // as a value both branches leave their result, the join stores it once
      {"func f(a: int): int {\n"
       "  val x = if (a) { 10 } else { 20 }\n"
       "  return x\n"
       "}",
       0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 6  ; 00012\n"
       "00006  PushConst 0  ; 10\n"
       "00009  Jump 3  ; 00015\n"
       "00012  PushConst 1  ; 20\n"
       "00015  StoreLocal 1\n"
       "00018  LoadLocal 1\n"
       "00021  Return\n"
       "00022  Return\n"},

      // as a statement the unused value is popped once, after the join
      {"func f(a: int): int {\n"
       "  if (a) { 1 } else { 2 }\n"
       "  return 7\n"
       "}",
       0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 6  ; 00012\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Jump 3  ; 00015\n"
       "00012  PushConst 1  ; 2\n"
       "00015  Pop\n"
       "00016  PushConst 2  ; 7\n"
       "00019  Return\n"
       "00020  Return\n"},

      // else if is an if inside the else-branch, both ends land on the same spot
      {"func f(a: int, b: int): int {\n"
       "  if (a) { return 1 } else if (b) { return 2 } else { return 3 }\n"
       "}",
       0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 7  ; 00013\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Return\n"
       "00010  Jump 17  ; 00030\n"
       "00013  LoadLocal 1\n"
       "00016  JumpZero 7  ; 00026\n"
       "00019  PushConst 1  ; 2\n"
       "00022  Return\n"
       "00023  Jump 4  ; 00030\n"
       "00026  PushConst 2  ; 3\n"
       "00029  Return\n"
       "00030  Return\n"},

      // while: the condition is at the loop start, the end of the body jumps back
      {"func f(a: int): int { while (a) { return 1 } return 2 }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 7  ; 00013\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Return\n"
       "00010  Jump -13  ; 00000\n"
       "00013  PushConst 1  ; 2\n"
       "00016  Return\n"
       "00017  Return\n"},

      // a value in the body is popped on every round
      {"func f(a: int) { while (a) { 1 } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 7  ; 00013\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Pop\n"
       "00010  Jump -13  ; 00000\n"
       "00013  Return\n"},

      // an empty body is just the condition and the way back
      {"func f(a: int) { while (a) { } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 3  ; 00009\n"
       "00006  Jump -9  ; 00000\n"
       "00009  Return\n"},

      // nested loops each jump back to their own condition
      {"func f(a: int, b: int) { while (a) { while (b) { } } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 12  ; 00018\n"
       "00006  LoadLocal 1\n"
       "00009  JumpZero 3  ; 00015\n"
       "00012  Jump -9  ; 00006\n"
       "00015  Jump -18  ; 00000\n"
       "00018  Return\n"},

      // as a statement an assignment only stores, nothing to pop
      {"func f() {\n  var x = 1\n  x = 2\n}", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  StoreLocal 0\n"
       "00006  PushConst 1  ; 2\n"
       "00009  StoreLocal 0\n"
       "00012  Return\n"},

      // as a value the target is read again after the store
      {"func f(): int {\n  var x = 1\n  return x = 2\n}", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  StoreLocal 0\n"
       "00006  PushConst 1  ; 2\n"
       "00009  StoreLocal 0\n"
       "00012  LoadLocal 0\n"
       "00015  Return\n"
       "00016  Return\n"},

      // compound: the target is the left operand, so it is loaded first
      {"func f(a: int, b: int) {\n  var x = a\n  x -= b\n}", 0,
       "00000  LoadLocal 0\n"
       "00003  StoreLocal 2\n"
       "00006  LoadLocal 2\n"
       "00009  LoadLocal 1\n"
       "00012  SubInt\n"
       "00013  StoreLocal 2\n"
       "00016  Return\n"},
      {"func f(a: int, b: int): int {\n  var x = a\n  return x /= b\n}", 0,
       "00000  LoadLocal 0\n"
       "00003  StoreLocal 2\n"
       "00006  LoadLocal 2\n"
       "00009  LoadLocal 1\n"
       "00012  DivInt\n"
       "00013  StoreLocal 2\n"
       "00016  LoadLocal 2\n"
       "00019  Return\n"
       "00020  Return\n"},

      // in a chain only the inner assignment is read back
      {"func f() {\n  var x = 1\n  var y = 2\n  x = y = 3\n}", 0,
       "00000  PushConst 0  ; 1\n"
       "00003  StoreLocal 0\n"
       "00006  PushConst 1  ; 2\n"
       "00009  StoreLocal 1\n"
       "00012  PushConst 2  ; 3\n"
       "00015  StoreLocal 1\n"
       "00018  LoadLocal 1\n"
       "00021  StoreLocal 0\n"
       "00024  Return\n"},

      // a braceless loop body is a statement too
      {"func f(a: int) {\n  var i = 0\n  while (i < a) i += 1\n}", 0,
       "00000  PushConst 0  ; 0\n"
       "00003  StoreLocal 1\n"
       "00006  LoadLocal 1\n"
       "00009  LoadLocal 0\n"
       "00012  LessInt\n"
       "00013  JumpZero 13  ; 00029\n"
       "00016  LoadLocal 1\n"
       "00019  PushConst 1  ; 1\n"
       "00022  AddInt\n"
       "00023  StoreLocal 1\n"
       "00026  Jump -23  ; 00006\n"
       "00029  Return\n"},

      // as a statement, prefix and postfix are the same update
      {"func f() {\n  var x = 5\n  x++\n}", 0,
       "00000  PushConst 0  ; 5\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  PushConst 1  ; 1\n"
       "00012  AddInt\n"
       "00013  StoreLocal 0\n"
       "00016  Return\n"},
      {"func f() {\n  var x = 5\n  ++x\n}", 0,
       "00000  PushConst 0  ; 5\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  PushConst 1  ; 1\n"
       "00012  AddInt\n"
       "00013  StoreLocal 0\n"
       "00016  Return\n"},

      // postfix keeps the old value underneath the update
      {"func f(): int {\n  var x = 5\n  return x++\n}", 0,
       "00000  PushConst 0  ; 5\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  LoadLocal 0\n"
       "00012  PushConst 1  ; 1\n"
       "00015  AddInt\n"
       "00016  StoreLocal 0\n"
       "00019  Return\n"
       "00020  Return\n"},

      // prefix reads the new value afterwards
      {"func f(): int {\n  var x = 5\n  return --x\n}", 0,
       "00000  PushConst 0  ; 5\n"
       "00003  StoreLocal 0\n"
       "00006  LoadLocal 0\n"
       "00009  PushConst 1  ; 1\n"
       "00012  SubInt\n"
       "00013  StoreLocal 0\n"
       "00016  LoadLocal 0\n"
       "00019  Return\n"
       "00020  Return\n"},

      // as a condition the old value decides
      {"func f(a: int) {\n  var x = a\n  while (x--) { }\n}", 0,
       "00000  LoadLocal 0\n"
       "00003  StoreLocal 1\n"
       "00006  LoadLocal 1\n"
       "00009  LoadLocal 1\n"
       "00012  PushConst 0  ; 1\n"
       "00015  SubInt\n"
       "00016  StoreLocal 1\n"
       "00019  JumpZero 3  ; 00025\n"
       "00022  Jump -19  ; 00006\n"
       "00025  Return\n"},

      // break jumps behind the loop, continue back to the condition
      {"func f(a: int) { while (a) { break } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 6  ; 00012\n"
       "00006  Jump 3  ; 00012\n"
       "00009  Jump -12  ; 00000\n"
       "00012  Return\n"},
      {"func f(a: int) { while (a) { continue } }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 6  ; 00012\n"
       "00006  Jump -9  ; 00000\n"
       "00009  Jump -12  ; 00000\n"
       "00012  Return\n"},

      // the waiting 5 is popped on the path that leaves, and only there
      {"func f(a: int, b: bool) {\n  var x = 0\n"
       "  while (a) { x = 5 + if (b) { break } else { 1 } }\n}",
       0,
       "00000  PushConst 0  ; 0\n"
       "00003  StoreLocal 2\n"
       "00006  LoadLocal 0\n"
       "00009  JumpZero 26  ; 00038\n"
       "00012  PushConst 1  ; 5\n"
       "00015  LoadLocal 1\n"
       "00018  JumpZero 7  ; 00028\n"
       "00021  Pop\n"
       "00022  Jump 13  ; 00038\n"
       "00025  Jump 3  ; 00031\n"
       "00028  PushConst 2  ; 1\n"
       "00031  AddInt\n"
       "00032  StoreLocal 2\n"
       "00035  Jump -32  ; 00006\n"
       "00038  Return\n"},

      // &&: a false left side skips the right one and pushes false
      {"func f(a: int, b: int): bool { return a && b }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 8  ; 00014\n"
       "00006  LoadLocal 1\n"
       "00009  Not\n"
       "00010  Not\n"
       "00011  Jump 3  ; 00017\n"
       "00014  PushConst 0  ; 0\n"
       "00017  Return\n"
       "00018  Return\n"},

      // ||: a true left side pushes true and skips the right one
      {"func f(a: int, b: int): bool { return a || b }", 0,
       "00000  LoadLocal 0\n"
       "00003  JumpZero 6  ; 00012\n"
       "00006  PushConst 0  ; 1\n"
       "00009  Jump 5  ; 00017\n"
       "00012  LoadLocal 1\n"
       "00015  Not\n"
       "00016  Not\n"
       "00017  Return\n"
       "00018  Return\n"},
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
      p_Fiber,
      p_Compiled.result.first_chunk +
          p_Compiled.checked.result.symbols.get_function(l_Id)
              .target_index));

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

      // bool values are 1 and 0 in their slot
      {"func f(): bool { return true }", "f", {}, 1},
      {"func f(): bool { return false }", "f", {}, 0},
      {"func f(): bool { return !true }", "f", {}, 0},
      {"func f(): bool { return !false }", "f", {}, 1},
      {"func f(): bool {\n  val ok = true\n  return !ok\n}", "f", {}, 0},
      {"func f(): bool {\n  var done: bool\n  return !done\n}", "f", {}, 1},

      // comparisons, below / equal / above
      {"func f(a: int, b: int): bool { return a < b }", "f", {1, 2}, 1},
      {"func f(a: int, b: int): bool { return a < b }", "f", {2, 2}, 0},
      {"func f(a: int, b: int): bool { return a < b }", "f", {-1, 1}, 1},
      {"func f(a: int, b: int): bool { return a <= b }", "f", {2, 2}, 1},
      {"func f(a: int, b: int): bool { return a <= b }", "f", {3, 2}, 0},
      {"func f(a: int, b: int): bool { return a > b }", "f", {3, 2}, 1},
      {"func f(a: int, b: int): bool { return a > b }", "f", {2, 2}, 0},
      {"func f(a: int, b: int): bool { return a > b }", "f", {1, -1}, 1},
      {"func f(a: int, b: int): bool { return a >= b }", "f", {2, 2}, 1},
      {"func f(a: int, b: int): bool { return a >= b }", "f", {1, 2}, 0},
      {"func f(a: int, b: int): bool { return a == b }", "f", {4, 4}, 1},
      {"func f(a: int, b: int): bool { return a == b }", "f", {4, 5}, 0},
      {"func f(a: int, b: int): bool { return a != b }", "f", {4, 5}, 1},
      {"func f(a: int, b: int): bool { return a != b }", "f", {4, 4}, 0},

      // bool equality
      {"func f(): bool { return true == true }", "f", {}, 1},
      {"func f(): bool { return true == false }", "f", {}, 0},
      {"func f(): bool { return true != false }", "f", {}, 1},
      {"func f(a: int): bool { return (a < 3) == (a > 1) }", "f", {2}, 1},
      {"func f(a: int): bool { return (a < 3) == (a > 1) }", "f", {5}, 0},

      // precedence at run time
      {"func f(): bool { return 1 + 2 == 3 }", "f", {}, 1},
      {"func f(): bool { return 1 + 2 < 2 * 2 }", "f", {}, 1},
      {"func f(): bool { return 2 * 3 >= 7 }", "f", {}, 0},
      {"func f(a: int): bool { return -a < 0 }", "f", {5}, 1},
      {"func f(a: int): bool { return !(a < 0) }", "f", {5}, 1},
      {"func f(): bool { return 1 < 2 == true }", "f", {}, 1},
      {"func f(): bool { return true == false == false }", "f", {}, 1},

      // comparisons flow through locals and calls
      {"func f(a: int): bool {\n  val big = a > 10\n  return !big\n}", "f",
       {5}, 1},
      {"func less(a: int, b: int): bool { return a < b }\n"
       "func main(): bool { return less(1, 2) == less(3, 4) }",
       "main", {}, 1},

      // if with returns in both branches
      {"func f(a: int): int { if (a) { return 1 } else { return 2 } }", "f",
       {1}, 1},
      {"func f(a: int): int { if (a) { return 1 } else { return 2 } }", "f",
       {0}, 2},
      {"func f(a: int): int { if (a) { return 1 } else { return 2 } }", "f",
       {-5}, 1},

      // without else the code after the if runs when the condition is false
      {"func f(a: int): int { if (a) { return 1 } return 2 }", "f", {1}, 1},
      {"func f(a: int): int { if (a) { return 1 } return 2 }", "f", {0}, 2},

      // a comparison as the condition
      {"func f(a: int): int { if (a < 0) { return -a } else { return a } }",
       "f", {-5}, 5},
      {"func f(a: int): int { if (a < 0) { return -a } else { return a } }",
       "f", {5}, 5},

      // statements as bodies
      {"func f(a: int): int { if (a) return 1 else return 2 }", "f", {1}, 1},
      {"func f(a: int): int { if (a) return 1 else return 2 }", "f", {0}, 2},

      // empty bodies
      {"func f(a: int): int { if (a) { } return 5 }", "f", {1}, 5},
      {"func f(a: int): int { if (a) { } return 5 }", "f", {0}, 5},
      {"func f(a: int): int { if (a) { return 1 } else { } return 5 }", "f",
       {0}, 5},

      // if as a value
      {"func f(a: int): int { val x = if (a) { 10 } else { 20 }\n"
       "return x }",
       "f", {1}, 10},
      {"func f(a: int): int { val x = if (a) { 10 } else { 20 }\n"
       "return x }",
       "f", {0}, 20},
      {"func f(a: int): int { return if (a) { 10 } else { 20 } }", "f", {1},
       10},
      {"func f(a: int): int { return if (a) { 10 } else { 20 } }", "f", {0},
       20},
      {"func f(a: int): bool { return if (a) { true } else { false } }", "f",
       {2}, 1},
      {"func f(a: int): bool { return if (a) { true } else { false } }", "f",
       {0}, 0},
      {"func f(a: int): int { return 1 + if (a) { 10 } else { 20 } }", "f",
       {1}, 11},
      {"func g(x: int): int { return x + 1 }\n"
       "func f(a: int): int { return g(if (a) { 1 } else { 2 }) }",
       "f", {0}, 3},

      // locals declared inside a branch
      {"func f(a: int): int {\n"
       "  val x = if (a) {\n"
       "    val y = a + 1\n"
       "    y * 2\n"
       "  } else { 0 }\n"
       "  return x\n"
       "}",
       "f", {3}, 8},
      {"func f(a: int): int {\n"
       "  val x = if (a) {\n"
       "    val y = a + 1\n"
       "    y * 2\n"
       "  } else { 0 }\n"
       "  return x\n"
       "}",
       "f", {0}, 0},

      // a return in one branch, a value in the other
      {"func f(a: int): int { if (a) { return 1 } else { 2 }\n"
       "return 3 }",
       "f", {1}, 1},
      {"func f(a: int): int { if (a) { return 1 } else { 2 }\n"
       "return 3 }",
       "f", {0}, 3},

      // an if used as a statement leaves nothing on the stack
      {"func f(a: int): int { if (a) { 1 } else { 2 }\n"
       "return 7 }",
       "f", {1}, 7},
      {"func f(a: int): int { if (a) { 1 } else { 2 }\n"
       "return 7 }",
       "f", {0}, 7},
      {"func f(a: int): int { if (a) { 1 }\n"
       "return 7 }",
       "f", {1}, 7},

      // nesting and else if
      {"func f(a: int, b: int): int {\n"
       "  if (a) { if (b) { return 1 } else { return 2 } } else { return 3 }\n"
       "}",
       "f", {1, 1}, 1},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { if (b) { return 1 } else { return 2 } } else { return 3 }\n"
       "}",
       "f", {1, 0}, 2},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { if (b) { return 1 } else { return 2 } } else { return 3 }\n"
       "}",
       "f", {0, 1}, 3},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { return 1 } else if (b) { return 2 } else { return 3 }\n"
       "}",
       "f", {1, 0}, 1},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { return 1 } else if (b) { return 2 } else { return 3 }\n"
       "}",
       "f", {0, 1}, 2},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { return 1 } else if (b) { return 2 } else { return 3 }\n"
       "}",
       "f", {0, 0}, 3},

      // while: without assignment a loop can only end by its condition or a return
      {"func f(a: int): int { while (a) { return 1 } return 2 }", "f", {1},
       1},
      {"func f(a: int): int { while (a) { return 1 } return 2 }", "f", {0},
       2},
      {"func f(): int { while (false) { return 1 } return 2 }", "f", {}, 2},
      {"func f(a: int): int { while (a > 0) { return a } return -1 }", "f",
       {3}, 3},
      {"func f(a: int): int { while (a > 0) { return a } return -1 }", "f",
       {0}, -1},

      // values in the body are thrown away
      {"func f(a: int): int { while (a) { 1\n return 3 } return 2 }", "f",
       {1}, 3},
      {"func f(a: int): int { while (a) { 1\n return 3 } return 2 }", "f",
       {0}, 2},

      // locals declared in the body
      {"func f(a: int): int { while (a) { val x = a + 1\n return x } "
       "return 0 }",
       "f", {4}, 5},
      {"func f(a: int): int { while (a) { val x = a + 1\n return x } "
       "return 0 }",
       "f", {0}, 0},

      // nesting with loops and ifs
      {"func f(a: int, b: int): int {\n"
       "  while (a) { while (b) { return 1 }\n return 2 }\n"
       "  return 3\n"
       "}",
       "f", {1, 1}, 1},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { while (b) { return 1 }\n return 2 }\n"
       "  return 3\n"
       "}",
       "f", {1, 0}, 2},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { while (b) { return 1 }\n return 2 }\n"
       "  return 3\n"
       "}",
       "f", {0, 1}, 3},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { if (b) { return 1 } else { return 2 } }\n"
       "  return 3\n"
       "}",
       "f", {1, 1}, 1},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { if (b) { return 1 } else { return 2 } }\n"
       "  return 3\n"
       "}",
       "f", {1, 0}, 2},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { if (b) { return 1 } else { return 2 } }\n"
       "  return 3\n"
       "}",
       "f", {0, 0}, 3},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { while (b) { return 1 }\n return 2 } else { return 3 }\n"
       "}",
       "f", {1, 1}, 1},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { while (b) { return 1 }\n return 2 } else { return 3 }\n"
       "}",
       "f", {1, 0}, 2},
      {"func f(a: int, b: int): int {\n"
       "  if (a) { while (b) { return 1 }\n return 2 } else { return 3 }\n"
       "}",
       "f", {0, 1}, 3},

      // one loop after the other
      {"func f(a: int, b: int): int {\n"
       "  while (a) { return 1 }\n"
       "  while (b) { return 2 }\n"
       "  return 3\n"
       "}",
       "f", {0, 1}, 2},
      {"func f(a: int, b: int): int {\n"
       "  while (a) { return 1 }\n"
       "  while (b) { return 2 }\n"
       "  return 3\n"
       "}",
       "f", {0, 0}, 3},

      // assignment
      {"func f(a: int): int {\n  var x = a\n  x = x + 1\n  return x\n}", "f",
       {4}, 5},
      {"func f(a: int, b: int): int {\n  var x = a\n  x += b\n  return x\n}",
       "f", {2, 3}, 5},
      {"func f(a: int, b: int): int {\n  var x = a\n  x -= b\n  return x\n}",
       "f", {10, 4}, 6},
      {"func f(a: int, b: int): int {\n  var x = a\n  x *= b\n  return x\n}",
       "f", {-3, 4}, -12},
      {"func f(a: int, b: int): int {\n  var x = a\n  x /= b\n  return x\n}",
       "f", {-7, 2}, -3},
      {"func f(a: int): int {\n  var x = a\n  x += x\n  return x\n}", "f", {5},
       10},

      // the value of an assignment
      {"func f(a: int): int {\n  var x = 0\n  return x = a\n}", "f", {7}, 7},
      {"func f(a: int): int {\n  var x = 1\n  return x += a\n}", "f", {2}, 3},
      {"func f(a: int): int {\n  var x = 0\n  val y = x = a\n"
       "  return y + x\n}",
       "f", {4}, 8},
      {"func f(a: int): int {\n  var x = 0\n  var y = 0\n  x = y = a\n"
       "  return x * 10 + y\n}",
       "f", {3}, 33},
      {"func f(): int {\n  var x = 1\n  var y = 2\n  x += y += 3\n"
       "  return x * 10 + y\n}",
       "f", {}, 65},
      {"func g(v: int): int { return v }\n"
       "func f(a: int): int {\n  var x = 0\n  return g((x = a)) + x\n}",
       "f", {6}, 12},

      // left to right: what was loaded before the assignment stays old
      {"func f(): int {\n  var x = 10\n  return x + (x = 3)\n}", "f", {}, 13},
      {"func f(): int {\n  var x = 10\n  return (x = 3) + x\n}", "f", {}, 6},
      {"func f(): int {\n  var x = 10\n  x -= (x = 3)\n  return x\n}", "f", {},
       7},

      // in branches, with and without a value
      {"func f(a: int): int {\n  var x = 0\n  if (a) x = 1 else x = 2\n"
       "  return x\n}",
       "f", {1}, 1},
      {"func f(a: int): int {\n  var x = 0\n  if (a) x = 1 else x = 2\n"
       "  return x\n}",
       "f", {0}, 2},
      {"func f(a: int): int {\n  var x = 0\n"
       "  val y = if (a) { x = 5 } else { x = 6 }\n  return y * 10 + x\n}",
       "f", {1}, 55},
      {"func f(a: int): int {\n  var x = 0\n"
       "  val y = if (a) { x = 5 } else { x = 6 }\n  return y * 10 + x\n}",
       "f", {0}, 66},

      // loops that end through their condition
      {"func f(a: int): int {\n  var i = 0\n  var sum = 0\n"
       "  while (i < a) { i += 1\n sum += i }\n  return sum\n}",
       "f", {4}, 10},
      {"func f(a: int): int {\n  var i = 0\n  var sum = 0\n"
       "  while (i < a) { i += 1\n sum += i }\n  return sum\n}",
       "f", {0}, 0},
      {"func f(a: int): int {\n  var x = a\n  var n = 0\n"
       "  while (x -= 1) n += 1\n  return n\n}",
       "f", {4}, 3},
      // a local declared in the body is fresh on every round
      {"func f(a: int): int {\n  var i = 0\n  var sum = 0\n"
       "  while (i < a) { var x = 1\n x += i\n sum += x\n i += 1 }\n"
       "  return sum\n}",
       "f", {3}, 6},

      // ++ and -- as statements
      {"func f(a: int): int {\n  var x = a\n  x++\n  return x\n}", "f", {4},
       5},
      {"func f(a: int): int {\n  var x = a\n  x--\n  return x\n}", "f", {4},
       3},
      {"func f(a: int): int {\n  var x = a\n  ++x\n  return x\n}", "f", {4},
       5},
      {"func f(a: int): int {\n  var x = a\n  --x\n  return x\n}", "f", {4},
       3},

      // old value from postfix, new value from prefix, x * 10 shows both
      {"func f(a: int): int {\n  var x = a\n  val y = x++\n"
       "  return y * 10 + x\n}",
       "f", {4}, 45},
      {"func f(a: int): int {\n  var x = a\n  val y = x--\n"
       "  return y * 10 + x\n}",
       "f", {4}, 43},
      {"func f(a: int): int {\n  var x = a\n  val y = ++x\n"
       "  return y * 10 + x\n}",
       "f", {4}, 55},
      {"func f(a: int): int {\n  var x = a\n  val y = --x\n"
       "  return y * 10 + x\n}",
       "f", {4}, 33},

      // the old value is written back over the increment
      {"func f(a: int): int {\n  var x = a\n  x = x++\n  return x\n}", "f",
       {4}, 4},

      // left to right
      {"func f(): int {\n  var x = 1\n  val y = x++ + x++\n"
       "  return y * 10 + x\n}",
       "f", {}, 33},
      {"func f(): int {\n  var x = 1\n  return x + x++\n}", "f", {}, 2},
      {"func f(): int {\n  var x = 1\n  return ++x + x\n}", "f", {}, 4},

      {"func g(v: int): int { return v }\n"
       "func f(a: int): int {\n  var x = a\n  return g(x++) + x\n}",
       "f", {6}, 13},
      {"func f(a: int): int {\n  var x = 10\n  if (a) x++ else x--\n"
       "  return x\n}",
       "f", {1}, 11},
      {"func f(a: int): int {\n  var x = 10\n  if (a) x++ else x--\n"
       "  return x\n}",
       "f", {0}, 9},

      // loops
      {"func f(a: int): int {\n  var x = a\n  var n = 0\n"
       "  while (x--) n++\n  return n\n}",
       "f", {4}, 4},
      {"func f(a: int): int {\n  var x = a\n  var n = 0\n"
       "  while (--x) n++\n  return n\n}",
       "f", {4}, 3},
      {"func f(a: int): int {\n  var i = 0\n  var n = 0\n"
       "  while (i++ < a) n++\n  return n * 10 + i\n}",
       "f", {3}, 34},

      // break and continue
      {"func f(a: int): int {\n  var i = 0\n"
       "  while (true) { if (i == a) break\n i++ }\n  return i\n}",
       "f", {4}, 4},
      {"func f(a: int): int {\n  var i = 0\n  var sum = 0\n"
       "  while (i < a) { i++\n if (i == 2) continue\n sum += i }\n"
       "  return sum\n}",
       "f", {4}, 8},
      // only the inner loop is left
      {"func f(a: int): int {\n  var i = 0\n  var n = 0\n"
       "  while (i < a) { i++\n while (true) { n++\n break } }\n"
       "  return n * 10 + i\n}",
       "f", {3}, 33},
      // after an inner loop, break belongs to the outer one again
      {"func f(): int {\n  var n = 0\n"
       "  while (true) { while (false) { }\n n++\n break }\n  return n\n}",
       "f", {}, 1},
      // several breaks in one loop
      {"func f(a: int): int {\n  var i = 0\n"
       "  while (true) { i++\n if (i == a) break\n if (i == 10) break }\n"
       "  return i\n}",
       "f", {3}, 3},
      {"func f(a: int): int {\n  var i = 0\n"
       "  while (true) { i++\n if (i == a) break\n if (i == 10) break }\n"
       "  return i\n}",
       "f", {20}, 10},

      // what was waiting before the loop stays
      {"func f(): int {\n"
       "  return 100 + if (true) { while (true) { break }\n 1 } else { 2 }\n}",
       "f", {}, 101},

      // What waits inside the loop is popped. A leftover would sit between
      // the two arguments of the outer g and change the result.
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = 0\n"
       "  return g(7, if (true) {\n"
       "    while (true) { x = 1 + if (true) { break } else { 0 } }\n"
       "    2\n  } else { 3 })\n}",
       "f", {}, 72},
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = 0\n  var i = 0\n"
       "  return g(7, if (true) {\n"
       "    while (i < 3) { i++\n x = 1 + if (true) { continue } else { 0 } }\n"
       "    i\n  } else { 0 })\n}",
       "f", {}, 73},
      // the loaded target of a compound assignment
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = 5\n"
       "  return g(7, if (true) {\n"
       "    while (true) { x += if (true) { break } else { 1 } }\n"
       "    x\n  } else { 0 })\n}",
       "f", {}, 75},
      // an earlier argument
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = 0\n"
       "  return g(7, if (true) {\n"
       "    while (true) { x = g(4, if (true) { break } else { 0 }) }\n"
       "    2\n  } else { 3 })\n}",
       "f", {}, 72},

      // && and ||, the result is exactly 0 or 1
      {"func f(a: int, b: int): bool { return a && b }", "f", {0, 0}, 0},
      {"func f(a: int, b: int): bool { return a && b }", "f", {0, 7}, 0},
      {"func f(a: int, b: int): bool { return a && b }", "f", {5, 0}, 0},
      {"func f(a: int, b: int): bool { return a && b }", "f", {5, 7}, 1},
      {"func f(a: int, b: int): bool { return a || b }", "f", {0, 0}, 0},
      {"func f(a: int, b: int): bool { return a || b }", "f", {0, 7}, 1},
      {"func f(a: int, b: int): bool { return a || b }", "f", {5, 0}, 1},
      {"func f(a: int, b: int): bool { return a || b }", "f", {5, 7}, 1},
      {"func f(a: int): bool { return a > 0 && a < 10 && a != 5 }", "f", {3},
       1},
      {"func f(a: int): bool { return a > 0 && a < 10 && a != 5 }", "f", {5},
       0},
      // && first: the other grouping would give 0
      {"func f(a: int, b: int, c: int): bool { return a || b && c }", "f",
       {1, 0, 0}, 1},

      // the right side only runs when it has to
      {"func f(a: int): int {\n  var x = 0\n  val y = a && ++x\n  return x\n}",
       "f", {0}, 0},
      {"func f(a: int): int {\n  var x = 0\n  val y = a && ++x\n  return x\n}",
       "f", {1}, 1},
      {"func f(a: int): int {\n  var x = 0\n  val y = a || ++x\n  return x\n}",
       "f", {1}, 0},
      {"func f(a: int): int {\n  var x = 0\n  val y = a || ++x\n  return x\n}",
       "f", {0}, 1},
      // so it can guard a division
      {"func f(a: int, b: int): bool { return b != 0 && a / b > 1 }", "f",
       {10, 0}, 0},
      {"func f(a: int, b: int): bool { return b == 0 || a / b > 1 }", "f",
       {10, 0}, 1},

      // as conditions
      {"func f(a: int): int {\n  var i = 0\n"
       "  while (i < a && i < 3) i++\n  return i\n}",
       "f", {10}, 3},
      {"func f(a: int): int { if (a < 0 || a > 10) { return 1 } return 2 }",
       "f", {11}, 1},
      {"func f(a: int): int { if (a < 0 || a > 10) { return 1 } return 2 }",
       "f", {5}, 2},

      // break in the right side: nothing is waiting there, so nothing is
      // popped. A stray Pop would take the 7.
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = false\n"
       "  return g(7, if (true) {\n"
       "    while (true) { x = true && if (true) { break } else { false } }\n"
       "    2\n  } else { 3 })\n}",
       "f", {}, 72},
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = false\n"
       "  return g(7, if (true) {\n"
       "    while (true) { x = false || if (true) { break } else { false } }\n"
       "    2\n  } else { 3 })\n}",
       "f", {}, 72},
      // but what waits around the && or || is still popped
      {"func g(a: int, b: int): int { return a * 10 + b }\n"
       "func f(): int {\n  var x = false\n"
       "  return g(7, if (true) {\n"
       "    while (true) {\n"
       "      x = x == (false || if (true) { break } else { true })\n    }\n"
       "    2\n  } else { 3 })\n}",
       "f", {}, 72},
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

TEST(CompilerRun, WhileLeavesTheStackBalanced)
{
  // the loop runs once: the unused value is popped, then return leaves
  {
    Compiled l_Compiled;
    compile_file(l_Compiled, "func f(a: int) {\n"
                             "  while (a) { 1\n return }\n"
                             "}");
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_function(l_Compiled, "f", {1}, l_Fiber),
              Lode::RunResult::Ok);
    EXPECT_EQ(l_Fiber.stack_ptr, 0);
  }

  // the loop is skipped
  {
    Compiled l_Compiled;
    compile_file(l_Compiled, "func f(a: int) {\n"
                             "  while (a) { 1\n return }\n"
                             "}");
    ASSERT_TRUE(l_Compiled.ok);

    Lode::Fiber l_Fiber;
    EXPECT_EQ(run_function(l_Compiled, "f", {0}, l_Fiber),
              Lode::RunResult::Ok);
    EXPECT_EQ(l_Fiber.stack_ptr, 0);
  }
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
