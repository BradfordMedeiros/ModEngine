#ifndef MODENGINE_CVM_RISCV_VM_H
#define MODENGINE_CVM_RISCV_VM_H

#include "../scripting/bytecode_vm.h"

#include <array>
#include <functional>
#include <memory>
#include <ostream>
#include <string>

namespace modengine::cvm {

class RiscvVm final : public scripting::Vm {
public:
  using GuestArguments = std::array<std::uint64_t, 6>;
  using GuestDispatcher = std::function<std::uint64_t(RiscvVm&, std::uint32_t, const GuestArguments&)>;

  RiscvVm(std::string program, std::ostream& output, scripting::VmLimits limits = {});
  ~RiscvVm() override;

  void setGuestDispatcher(GuestDispatcher dispatcher);
  void registerHost(std::int32_t id, HostFunction function) override;
  scripting::RunResult run(std::uint64_t fuel) override;
  void requestSuspend() override;
  void resume() override;
  bool halted() const override;
  bool faulted() const override;
  bool suspended() const override;
  const std::optional<std::string>& fault() const override;
  std::size_t programCounter() const override;
  const std::vector<std::uint8_t>& memory() const override;
  std::size_t memorySize() const override;
  bool readMemory(std::size_t address, std::uint8_t* destination, std::size_t size) const override;
  bool writeMemory(std::size_t address, const std::uint8_t* source, std::size_t size) override;
  std::uint64_t instructionsExecuted() const override;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace modengine::cvm

#endif
