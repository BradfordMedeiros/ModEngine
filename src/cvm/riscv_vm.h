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

namespace modengine::scripting {

enum class RunResult { OutOfFuel, Suspended, Yielded, Halted, Faulted };

struct VmLimits {
  std::size_t memoryBytes = 64 * 1024;
  std::size_t maxStackValues = 1024;
  std::size_t maxLocalValues = 1024;
};

} // namespace modengine::scripting

namespace modengine::cvm {

class RiscvVm final {
public:
  using GuestArguments = std::array<std::uint64_t, 6>;
  using GuestDispatcher = std::function<std::uint64_t(RiscvVm&, std::uint32_t, const GuestArguments&)>;

  RiscvVm(std::string program, std::ostream& output, scripting::VmLimits limits = {});
  ~RiscvVm();

  void setGuestDispatcher(GuestDispatcher dispatcher);
  scripting::RunResult run(std::uint64_t fuel);
  void requestSuspend();
  void resume();
  bool halted() const;
  bool faulted() const;
  bool suspended() const;
  const std::optional<std::string>& fault() const;
  std::size_t programCounter() const;
  const std::vector<std::int32_t>& stack() const;
  bool pushValue(std::int32_t value);
  bool canPushValue() const;
  std::optional<std::int32_t> popValue();
  const std::vector<std::uint8_t>& memory() const;
  std::size_t memorySize() const;
  bool readMemory(std::size_t address, std::uint8_t* destination, std::size_t size) const;
  bool writeMemory(std::size_t address, const std::uint8_t* source, std::size_t size);
  std::uint64_t instructionsExecuted() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace modengine::cvm

#endif
