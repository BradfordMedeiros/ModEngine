#include "../src/scripting/c_program.h"

#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace modengine::scripting;

int main(int argc, char** argv) {
  std::string error;
  for (const char* invalid : {
      "wrong\nhalt 0\n", "MODVM1\njump -2\n", "MODVM1\nload -1\n",
      "MODVM1\nhalt 1\n", "MODVM1\nhost 42\n", "MODVM1\nunknown 0\n", "MODVM1\n"}) {
    std::istringstream input(invalid);
    assert(!loadCProgram(input, error) && !error.empty());
  }
  Vm invalidLocal({{Opcode::LoadLocal, 1}}, {0, 4, 1});
  assert(invalidLocal.run(1) == RunResult::Faulted);
  Vm emptyStore({{Opcode::StoreLocal, 0}}, {0, 4, 1});
  assert(emptyStore.run(1) == RunResult::Faulted);
  Vm memory({{Opcode::PushI32, 4}, {Opcode::PushI32, -123}, {Opcode::StoreMemoryI32},
             {Opcode::PushI32, 4}, {Opcode::LoadMemoryI32}, {Opcode::Halt}}, {8, 4, 0});
  assert(memory.run(2) == RunResult::OutOfFuel);
  memory.requestSuspend();
  assert(memory.run(1) == RunResult::Suspended && memory.memory()[4] == 0);
  memory.resume();
  assert(memory.run(1) == RunResult::OutOfFuel);
  assert(memory.memory()[4] == 0x85 && memory.memory()[5] == 0xff &&
         memory.memory()[6] == 0xff && memory.memory()[7] == 0xff);
  assert(memory.run(3) == RunResult::Halted && memory.stack().back() == -123);
  Vm invalidLoad({{Opcode::PushI32, 1}, {Opcode::LoadMemoryI32}}, {4, 4, 0});
  assert(invalidLoad.run(2) == RunResult::Faulted);
  Vm invalidStore({{Opcode::PushI32, -1}, {Opcode::PushI32, 2}, {Opcode::StoreMemoryI32}}, {4, 4, 0});
  assert(invalidStore.run(3) == RunResult::Faulted);
  Vm emptyLoad({{Opcode::LoadMemoryI32}}, {4, 4, 0});
  assert(emptyLoad.run(1) == RunResult::Faulted);
  Vm shortStore({{Opcode::PushI32, 1}, {Opcode::StoreMemoryI32}}, {4, 4, 0});
  assert(shortStore.run(2) == RunResult::Faulted);
  if (argc != 2 && argc != 3) {
    return 2;
  }
  std::ifstream input(argv[1]);
  auto program = loadCProgram(input, error);
  if (!program) {
    std::cerr << error << std::endl;
    return 1;
  }
  ScriptRuntime runtime;
  runtime.setFuelPerTick(4);
  const ScriptId id = startCProgram(runtime, std::move(*program), std::cout);
  const int limit = argc == 3 ? std::stoi(argv[2]) : 2000;
  for (int tick = 0; tick < limit; ++tick) {
    runtime.tick();
    const Vm* vm = runtime.get(id);
    if (vm->faulted()) {
      std::cerr << *vm->fault() << std::endl;
      return 1;
    }
    if (vm->halted()) {
      if (vm->stack().empty()) return 1;
      std::cout << "return:" << vm->stack().back() << std::endl;
      return 0;
    }
  }
  std::cout << "running" << std::endl;
  return 0;
}
