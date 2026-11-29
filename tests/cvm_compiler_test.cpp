#include "../src/cvm/compiler.h"
#include "../src/cvm/compile_and_load.h"
#include "../src/scripting/c_program.h"

#include <cassert>
#include <iostream>
#include <optional>
#include <sstream>

using namespace modengine::scripting;

struct Execution {
  std::string output;
  std::optional<std::int32_t> result;
};

Execution execute(const std::string& source, int maxTicks = 2000) {
  std::string error;
  const auto compiled = modengine::cvm::compile(source, error);
  if (!compiled) {
    std::cerr << error << std::endl;
    std::abort();
  }
  std::istringstream input(*compiled);
  auto program = loadCProgram(input, error);
  assert(program);
  ScriptRuntime runtime;
  runtime.setFuelPerTick(4);
  std::ostringstream output;
  const auto id = startCProgram(runtime, std::move(*program), output);
  for (int tick = 0; tick < maxTicks; ++tick) {
    runtime.tick();
    const auto* vm = runtime.get(id);
    if (vm->faulted()) {
      std::cerr << *vm->fault() << std::endl;
      std::abort();
    }
    if (vm->halted()) {
      assert(!vm->stack().empty());
      return {output.str(), vm->stack().back()};
    }
  }
  return {output.str(), std::nullopt};
}

int main(int argc, char** argv) {
  if (argc == 2) {
    std::string error;
    auto program = modengine::cvm::compileAndLoad(argv[1], error);
    if (!program) {
      std::cerr << error << std::endl;
      return 1;
    }
    ScriptRuntime runtime;
    runtime.setFuelPerTick(4);
    const auto id = startCProgram(runtime, std::move(*program), std::cout);
    for (int tick = 0; tick < 2000; ++tick) {
      runtime.tick();
      const auto* vm = runtime.get(id);
      if (vm->faulted()) {
        std::cerr << *vm->fault() << std::endl;
        return 1;
      }
      if (vm->halted()) return 0;
    }
    return 1;
  }
  if (argc == 3) {
    std::string error;
    if (!modengine::cvm::compileFile(argv[1], argv[2], error)) {
      std::cerr << error << std::endl;
      return 1;
    }
    return 0;
  }
  assert(argc == 1);
  const std::string declaration = "extern void engine_print_i32(int value);\n";
  auto result = execute(declaration + R"(
    int main(void) {
      int count = 0;
      while (count < 3) {
        engine_print_i32(count);
        count = count + 1;
      }
      return count;
    }
  )");
  assert(result.output == "0\n1\n2\n" && result.result == 3);

  result = execute(declaration + R"(
    int main(void) {
      int x = !0 * 3;
      if (x == 3) { int x = 7; engine_print_i32(x); }
      else { engine_print_i32(99); }
      if (x != 3) { return 99; }
      return x + 2 * 4;
    }
  )");
  assert(result.output == "7\n" && result.result == 11);

  result = execute(declaration + R"(
    int main(void) {
      if (0) { engine_print_i32(1); }
      else { engine_print_i32(-7 / 2); }
      return -7 / 2 == -3;
    }
  )");
  assert(result.output == "-3\n" && result.result == 1);

  result = execute(R"(
    extern void modprint(const char*, ...);
    struct Point { int x; int y; };
    struct Bounds { struct Point min; struct Point max; int id; };
    int main(void) {
      struct Bounds bounds = {{-3, 5}, {7}, 9};
      struct Bounds copy;
      copy = bounds;
      copy.max.y = 11;
      int total;
      total = copy.min.x + copy.max.y;
      modprint("%d %d %d\n", bounds.min.x, copy.max.y, bounds.max.y);
      return total;
    }
  )");
  assert(result.output == "-3 11 0\n" && result.result == 8);

  result = execute(R"(
    struct Point { int x; int y; };
    struct Box { struct Point point; };
    int main(void) {
      struct Point p = {12, 4,};
      struct Box box = {{1}};
      box.point = p;
      p.x = 2;
      return box.point.x + box.point.y;
    }
  )");
  assert(result.result == 16);

  result = execute(R"(
    extern void modprint(const char *format, ...);
    int main(void) {
      int value = -12;
      modprint("Hello %s!\nvalue=%d, %i, %c, 100%%\t\"ok\"\\\n", "world", value, 3, 65);
      modprint("done");
      return 0;
    }
  )");
  assert(result.output == "Hello world!\nvalue=-12, 3, A, 100%\t\"ok\"\\\ndone");
  assert(result.result == 0);

  result = execute(R"(
    extern void modprint(const char*, ...);
    int main(void) { modprint("%d\n", 9); return 0; }
  )");
  assert(result.output == "9\n" && result.result == 0);

  {
    std::string error;
    const auto compiled = modengine::cvm::compile(
        "extern void modprint(const char*, ...); int main(void) { modprint(\"prefix %d\", 1 / 0); return 0; }", error);
    assert(compiled);
    std::istringstream input(*compiled);
    auto program = loadCProgram(input, error);
    assert(program);
    ScriptRuntime runtime;
    std::ostringstream output;
    const auto id = startCProgram(runtime, std::move(*program), output);
    runtime.tick();
    assert(runtime.get(id)->faulted() && output.str().empty());
  }

  result = execute(declaration + "int main(void) { for (;;) { engine_print_i32(42); } }", 8);
  assert(result.output == "42\n42\n42\n42\n42\n42\n42\n42\n42\n42\n42\n");
  assert(!result.result);

  for (const auto& source : std::vector<std::string>{
      "int main(void) { return missing; }",
      "int main(void) { int x = x; return x; }",
      "int main(void) { int unsigned = 1; return 0; }",
      declaration + "int main(void) { int engine_print_i32 = 1; return 0; }",
      "int main(void) { engine_print_i32(1); return 0; }",
      "int main(void) { return 012; }",
      "int main(void) { return 2147483648; }",
      "int main(void) { // comment \\\nreturn 1;\n return 0; }",
      "int main(void) { return 0; } int other(void) { return 1; }",
      "#include <stdlib.h>\nint main(void) { return 0; }",
      "int main(void) { modprint(\"hello\"); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { modprint(\"%s\", 1); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { modprint(\"%d\"); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { modprint(\"hello\", 1); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { modprint(\"%\", 1); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { modprint(\"\\0\"); return 0; }",
      "extern void modprint(const char*, ...); int main(void) { int modprint = 0; return 0; }",
      "struct S { int x; int x; }; int main(void) { return 0; }",
      "struct S { int x; }; int main(void) { struct S s; return s.unknown; }",
      "struct S { int x; }; int main(void) { struct S s = {1, 2}; return 0; }",
      "struct S { int x; }; struct T { int x; }; int main(void) { struct S s; struct T t; s = t; return 0; }",
  }) {
    std::string error;
    assert(!modengine::cvm::compile(source, error) && !error.empty());
  }
  return 0;
}
