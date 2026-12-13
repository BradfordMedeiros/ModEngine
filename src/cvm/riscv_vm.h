#ifndef MODENGINE_CVM_RISCV_VM_H
#define MODENGINE_CVM_RISCV_VM_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>
#include <algorithm>
#include <array>
#include <any>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <glm/vec3.hpp>
#include "../cscript/cscript_binding.h"


namespace modengine::scripting {

enum class RunResult { OutOfFuel, Suspended, Yielded, Halted, Faulted };

struct VmLimits {
  std::size_t memoryBytes = 64 * 1024;
  std::size_t maxStackValues = 1024;
  std::size_t maxLocalValues = 1024;
};

} // namespace modengine::scripting

namespace modengine::cvm {

struct RiscvMachine;
struct RiscvMachineDeleter {
  void operator()(RiscvMachine* machine) const;
};

struct RiscvVm {
  std::unique_ptr<RiscvMachine, RiscvMachineDeleter> machine;
  std::ostream* output = nullptr;
  std::size_t memoryLimit = 0;
  std::size_t stackLimit = 0;
  std::vector<std::int32_t> stack;
  std::uint64_t instructions = 0;
  std::uint64_t scriptId = 0;
  std::optional<std::string> error;
  bool isHalted = false;
  bool isSuspended = false;
  bool suspendRequested = false;
  bool hibernateRequested = false;
  bool yieldRequested = false;
  std::vector<std::string> waitingEvents;
  std::optional<std::string> triggeredEvent;
  std::optional<double> waitingUntil;
  bool waitingOnRealtime = false;
  double realtimeSeconds = 0.0;
  double gameTimeSeconds = 0.0;
};

namespace detail {

std::size_t guestAddress(std::uint64_t address);
std::int32_t readInt32(std::uint64_t word);
glm::vec3 readVec3(RiscvVm& vm, std::uint64_t address);
std::string readString(RiscvVm& vm, std::uint64_t address);
std::uint64_t writeResult(RiscvVm& vm, std::int32_t value, std::uint64_t address);
std::uint64_t writeResult(RiscvVm& vm, std::optional<std::int32_t> value, std::uint64_t address);
std::uint64_t writeResult(RiscvVm& vm, std::optional<glm::vec3> value, std::uint64_t address);
std::uint64_t writeResult(RiscvVm& vm, std::optional<std::string> value, std::uint64_t address);

} // namespace detail

void init(RiscvVm& vm, std::string program, std::ostream& output, scripting::VmLimits limits = {});
scripting::RunResult run(RiscvVm& vm, std::uint64_t fuel);
bool saveToFile(const RiscvVm& vm, const std::string& path, std::string& error);
std::shared_ptr<RiscvVm> loadFromFile(
    const std::string& path, std::ostream& output, std::string& error);
bool readMemory(const RiscvVm& vm, std::size_t address, std::uint8_t* destination, std::size_t size);
bool writeMemory(RiscvVm& vm, std::size_t address, const std::uint8_t* source, std::size_t size);

} // namespace modengine::cvm

struct AdditionalVmSysCalls {
  std::string header;
  std::function<std::uint64_t(modengine::cvm::RiscvVm& guest, std::uint32_t id, const std::array<std::uint64_t, 6>& arguments)> dispatchVmSyscalls = [](
    modengine::cvm::RiscvVm& guest, std::uint32_t id, const std::array<std::uint64_t, 6>& arguments
  ) -> std::uint64_t {
    throw std::runtime_error("AdditionalVmSysCalls unknown engine API function");
    return 0;
  };
};


#endif
