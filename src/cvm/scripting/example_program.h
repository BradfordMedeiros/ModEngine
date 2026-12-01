#ifndef MODENGINE_SCRIPT_EXAMPLE_PROGRAM_H
#define MODENGINE_SCRIPT_EXAMPLE_PROGRAM_H

#include "script_runtime.h"

#include <ostream>

namespace modengine::scripting {

inline ScriptId createPrintExample(ScriptRuntime& runtime, std::ostream& output) {
  constexpr char message[] = "Hello from the ModEngine VM!";
  constexpr std::int32_t printHostId = 1;
  const ScriptId id = runtime.create({
    {Opcode::PushI32, 0},
    {Opcode::PushI32, sizeof(message) - 1},
    {Opcode::CallHost, printHostId},
    {Opcode::Yield},
    {Opcode::Jump, -5},
  });
  Vm& vm = *runtime.get(id);
  vm.writeMemory(0, reinterpret_cast<const std::uint8_t*>(message), sizeof(message) - 1);
  vm.registerHost(printHostId, [&output](Vm& current, std::int32_t) {
    if (current.stack().size() < 2) {
      current.fail("print requires address and length");
      return HostResult::Fault;
    }
    const auto start = current.stack().size() - 2;
    const auto address = current.stack()[start];
    const auto length = current.stack()[start + 1];
    if (address < 0 || length < 0 || length > 4096 ||
        static_cast<std::size_t>(address) > current.memorySize() ||
        static_cast<std::size_t>(length) > current.memorySize() - static_cast<std::size_t>(address)) {
      current.fail("invalid print memory range");
      return HostResult::Fault;
    }
    if (length != 0) {
      output.write(reinterpret_cast<const char*>(current.memory().data() + address), length);
    }
    output << std::endl;
    current.popValue();
    current.popValue();
    return HostResult::Continue;
  });
  return id;
}

} // namespace modengine::scripting

#endif
