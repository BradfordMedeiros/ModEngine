#include "riscv_vm.h"

#include <libriscv/machine.hpp>

#include <algorithm>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace modengine::cvm {
namespace {

using Machine = riscv::Machine<riscv::RISCV64>;

struct HostContext {
  RiscvVm* vm;
  std::ostream* output;
  RiscvVm::GuestDispatcher dispatcher;
  bool yieldRequested = false;
};

void rejectSyscall(Machine&, std::size_t) {
  throw std::runtime_error("unknown guest host call");
}

void initializeSyscalls() {
  static std::once_flag initialized;
  std::call_once(initialized, [] {
    Machine::syscall_handlers = Machine::initialize_syscalls();
    Machine::on_unhandled_syscall = rejectSyscall;
    Machine::install_syscall_handler(93, [](Machine& machine) {
      machine.stop();
    });
    Machine::install_syscall_handler(400, [](Machine& machine) {
      auto* context = machine.get_userdata<HostContext>();
      context->output->put(static_cast<char>(static_cast<unsigned char>(machine.sysarg<int>(0))));
    });
    Machine::install_syscall_handler(402, [](Machine& machine) {
      machine.get_userdata<HostContext>()->output->flush();
    });
    Machine::install_syscall_handler(403, [](Machine&) {
      throw std::runtime_error("unsupported modprint format");
    });
    Machine::install_syscall_handler(404, [](Machine& machine) {
      auto& context = *machine.get_userdata<HostContext>();
      if (!context.dispatcher) throw std::runtime_error("engine API is not bound");
      const auto id = machine.sysarg<std::uint64_t>(0);
      const auto address = machine.sysarg<std::uint64_t>(1);
      if (id > std::numeric_limits<std::uint32_t>::max() ||
          address > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error("invalid engine API call");
      }
      std::array<std::uint8_t, 48> bytes{};
      if (!context.vm->readMemory(static_cast<std::size_t>(address), bytes.data(), bytes.size())) {
        throw std::runtime_error("invalid engine API arguments");
      }
      RiscvVm::GuestArguments args{};
      for (std::size_t i = 0; i < args.size(); ++i) {
        for (std::size_t j = 0; j < 8; ++j) {
          args[i] |= static_cast<std::uint64_t>(bytes[i * 8 + j]) << (j * 8);
        }
      }
      machine.cpu.reg(10) = context.dispatcher(*context.vm, static_cast<std::uint32_t>(id), args);
    });
    Machine::install_syscall_handler(405, [](Machine& machine) {
      machine.get_userdata<HostContext>()->yieldRequested = true;
    });
  });
}

riscv::MachineOptions<riscv::RISCV64> optionsFor(scripting::VmLimits limits) {
  if (limits.memoryBytes < 4096) {
    throw std::invalid_argument("RISC-V guest memory limit must be at least 4096 bytes");
  }
  riscv::MachineOptions<riscv::RISCV64> options;
  options.memory_max = limits.memoryBytes;
  options.stack_size = static_cast<std::uint32_t>(
      std::min<std::size_t>(limits.memoryBytes / 2, 1024 * 1024));
  options.stack_size &= ~std::uint32_t(15);
  options.execute_segment_memory_max = limits.memoryBytes;
  options.use_memory_arena = false;
  options.use_shared_execute_segments = false;
  options.use_shared_rodata = false;
  return options;
}

} // namespace

struct RiscvVm::Impl {
  std::string binary;
  HostContext context;
  Machine machine;
  std::size_t memoryLimit;
  std::size_t stackLimit;
  std::vector<std::int32_t> stack;
  std::uint64_t instructions = 0;
  std::optional<std::string> error;
  bool isHalted = false;
  bool isSuspended = false;
  bool suspendRequested = false;

  Impl(RiscvVm* owner, std::string program, std::ostream& output, scripting::VmLimits limits)
      : binary(std::move(program)),
        context{owner, &output, {}},
        machine(std::string_view(binary), optionsFor(limits)),
        memoryLimit(limits.memoryBytes - limits.memoryBytes % 4096),
        stackLimit(limits.maxStackValues) {
    machine.set_userdata(&context);
  }
};

RiscvVm::RiscvVm(std::string program, std::ostream& output, scripting::VmLimits limits)
    : impl_(std::make_unique<Impl>(this, std::move(program), output, limits)) {
  initializeSyscalls();
}

RiscvVm::~RiscvVm() = default;

void RiscvVm::setGuestDispatcher(GuestDispatcher dispatcher) {
  impl_->context.dispatcher = std::move(dispatcher);
}

scripting::RunResult RiscvVm::run(std::uint64_t fuel) {
  using scripting::RunResult;
  if (impl_->error) return RunResult::Faulted;
  if (impl_->isHalted) return RunResult::Halted;
  if (impl_->isSuspended || impl_->suspendRequested) {
    impl_->isSuspended = true;
    impl_->suspendRequested = false;
    return RunResult::Suspended;
  }
  if (!fuel) return RunResult::OutOfFuel;
  try {
    impl_->machine.set_instruction_counter(0);
    impl_->machine.set_max_instructions(std::numeric_limits<std::uint64_t>::max());
    for (std::uint64_t i = 0; i < fuel; ++i) {
      ++impl_->instructions;
      impl_->machine.cpu.step_one();
      if (impl_->machine.max_instructions() == 0) {
        impl_->isHalted = true;
        const auto result = static_cast<std::int32_t>(impl_->machine.cpu.reg(10));
        if (!pushValue(result)) {
          impl_->error = "stack limit exceeded";
          impl_->isHalted = false;
          return RunResult::Faulted;
        }
        return RunResult::Halted;
      }
      if (impl_->suspendRequested) {
        impl_->suspendRequested = false;
        impl_->isSuspended = true;
        impl_->context.yieldRequested = false;
        return RunResult::Suspended;
      }
      if (impl_->context.yieldRequested) {
        impl_->context.yieldRequested = false;
        return RunResult::Yielded;
      }
    }
    return RunResult::OutOfFuel;
  } catch (const riscv::MachineException& error) {
    impl_->error = std::string(error.what()) + " (address " + std::to_string(error.data()) +
                   ", pc " + std::to_string(impl_->machine.cpu.pc()) + ")";
    return RunResult::Faulted;
  } catch (const std::exception& error) {
    impl_->error = error.what();
    return RunResult::Faulted;
  }
}

void RiscvVm::requestSuspend() { impl_->suspendRequested = true; }
void RiscvVm::resume() { impl_->isSuspended = false; impl_->suspendRequested = false; }
bool RiscvVm::halted() const { return impl_->isHalted; }
bool RiscvVm::faulted() const { return impl_->error.has_value(); }
bool RiscvVm::suspended() const { return impl_->isSuspended; }
const std::optional<std::string>& RiscvVm::fault() const { return impl_->error; }
std::size_t RiscvVm::programCounter() const { return impl_->machine.cpu.pc(); }
const std::vector<std::int32_t>& RiscvVm::stack() const { return impl_->stack; }
bool RiscvVm::pushValue(std::int32_t value) {
  if (!canPushValue()) return false;
  impl_->stack.push_back(value);
  return true;
}
bool RiscvVm::canPushValue() const { return impl_->stack.size() < impl_->stackLimit; }
std::optional<std::int32_t> RiscvVm::popValue() {
  if (impl_->stack.empty()) return std::nullopt;
  const auto value = impl_->stack.back();
  impl_->stack.pop_back();
  return value;
}
const std::vector<std::uint8_t>& RiscvVm::memory() const {
  throw std::logic_error("RISC-V guest memory is not contiguous; use readMemory");
}
std::size_t RiscvVm::memorySize() const { return impl_->memoryLimit; }
std::uint64_t RiscvVm::instructionsExecuted() const { return impl_->instructions; }

bool RiscvVm::readMemory(std::size_t address, std::uint8_t* destination, std::size_t size) const {
  if (!destination || size > impl_->memoryLimit ||
      address > std::numeric_limits<std::size_t>::max() - size) return false;
  try {
    impl_->machine.memory.memcpy_out(destination, address, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

bool RiscvVm::writeMemory(std::size_t address, const std::uint8_t* source, std::size_t size) {
  if (!source || size > impl_->memoryLimit ||
      address > std::numeric_limits<std::size_t>::max() - size) return false;
  try {
    impl_->machine.memory.memcpy(address, source, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

} // namespace modengine::cvm
