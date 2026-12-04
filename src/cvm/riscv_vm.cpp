#include "riscv_vm.h"

#include <libriscv/machine.hpp>

#include <algorithm>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace modengine::cvm {
namespace {

void rejectSyscall(riscv::Machine<riscv::RISCV64>&, std::size_t) {
  throw std::runtime_error("unknown guest host call");
}

void initializeSyscalls() {
  static std::once_flag initialized;
  std::call_once(initialized, [] {
    riscv::Machine<riscv::RISCV64>::syscall_handlers = riscv::Machine<riscv::RISCV64>::initialize_syscalls();
    riscv::Machine<riscv::RISCV64>::on_unhandled_syscall = rejectSyscall;
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(93, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.stop();
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(400, [](riscv::Machine<riscv::RISCV64>& machine) {
      auto* vm = machine.get_userdata<RiscvVm>();
      vm->output->put(static_cast<char>(static_cast<unsigned char>(machine.sysarg<int>(0))));
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(402, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.get_userdata<RiscvVm>()->output->flush();
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(403, [](riscv::Machine<riscv::RISCV64>&) {
      throw std::runtime_error("unsupported modprint format");
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(404, [](riscv::Machine<riscv::RISCV64>& machine) {
      auto& vm = *machine.get_userdata<RiscvVm>();
      if (!vm.dispatcher) {
        throw std::runtime_error("engine API is not bound");
      }
      const auto id = machine.sysarg<std::uint64_t>(0);
      const auto address = machine.sysarg<std::uint64_t>(1);
      if (id > std::numeric_limits<std::uint32_t>::max() ||
          address > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error("invalid engine API call");
      }
      std::array<std::uint8_t, 48> bytes{};
      if (!readMemory(vm, static_cast<std::size_t>(address), bytes.data(), bytes.size())) {
        throw std::runtime_error("invalid engine API arguments");
      }
      std::array<std::uint64_t, 6> args{};
      for (std::size_t i = 0; i < args.size(); ++i) {
        for (std::size_t j = 0; j < 8; ++j) {
          args[i] |= static_cast<std::uint64_t>(bytes[i * 8 + j]) << (j * 8);
        }
      }
      machine.cpu.reg(10) = vm.dispatcher(vm, static_cast<std::uint32_t>(id), args);
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(405, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.get_userdata<RiscvVm>()->yieldRequested = true;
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

struct RiscvMachine {
  std::string binary;
  std::unique_ptr<riscv::Machine<riscv::RISCV64>> machine;
};

void RiscvMachineDeleter::operator()(RiscvMachine* machine) const {
  delete machine;
}

void init(RiscvVm& vm, std::string program, std::ostream& output, scripting::VmLimits limits) {
  auto machine = std::unique_ptr<RiscvMachine, RiscvMachineDeleter>(new RiscvMachine);
  machine->binary = std::move(program);
  machine->machine = std::make_unique<riscv::Machine<riscv::RISCV64>>(
      std::string_view(machine->binary), optionsFor(limits));
  initializeSyscalls();
  vm = {};
  vm.machine = std::move(machine);
  vm.output = &output;
  vm.memoryLimit = limits.memoryBytes - limits.memoryBytes % 4096;
  vm.stackLimit = limits.maxStackValues;
}

scripting::RunResult run(RiscvVm& vm, std::uint64_t fuel) {
  using scripting::RunResult;
  if (vm.error) {
    return RunResult::Faulted;
  }
  if (vm.isHalted) {
    return RunResult::Halted;
  }
  if (vm.isSuspended || vm.suspendRequested) {
    vm.isSuspended = true;
    vm.suspendRequested = false;
    return RunResult::Suspended;
  }
  if (!fuel) {
    return RunResult::OutOfFuel;
  }
  try {
    auto& machine = *vm.machine->machine;
    machine.set_userdata(&vm);
    machine.set_instruction_counter(0);
    machine.set_max_instructions(std::numeric_limits<std::uint64_t>::max());
    for (std::uint64_t i = 0; i < fuel; ++i) {
      ++vm.instructions;
      machine.cpu.step_one();
      if (machine.max_instructions() == 0) {
        vm.isHalted = true;
        const auto result = static_cast<std::int32_t>(machine.cpu.reg(10));
        if (vm.stack.size() >= vm.stackLimit) {
          vm.error = "stack limit exceeded";
          vm.isHalted = false;
          return RunResult::Faulted;
        }
        vm.stack.push_back(result);
        return RunResult::Halted;
      }
      if (vm.suspendRequested) {
        vm.suspendRequested = false;
        vm.isSuspended = true;
        vm.yieldRequested = false;
        return RunResult::Suspended;
      }
      if (vm.yieldRequested) {
        vm.yieldRequested = false;
        return RunResult::Yielded;
      }
    }
    return RunResult::OutOfFuel;
  } catch (const riscv::MachineException& error) {
    vm.error = std::string(error.what()) + " (address " + std::to_string(error.data()) +
               ", pc " + std::to_string(vm.machine->machine->cpu.pc()) + ")";
    return RunResult::Faulted;
  } catch (const std::exception& error) {
    vm.error = error.what();
    return RunResult::Faulted;
  }
}

void requestSuspend(RiscvVm& vm) {
  vm.suspendRequested = true;
}

void resume(RiscvVm& vm) {
  vm.isSuspended = false;
  vm.suspendRequested = false;
}

bool readMemory(const RiscvVm& vm, std::size_t address, std::uint8_t* destination, std::size_t size) {
  if (!destination || size > vm.memoryLimit ||
      address > std::numeric_limits<std::size_t>::max() - size) {
    return false;
  }
  try {
    vm.machine->machine->memory.memcpy_out(destination, address, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

bool writeMemory(RiscvVm& vm, std::size_t address, const std::uint8_t* source, std::size_t size) {
  if (!source || size > vm.memoryLimit || address > std::numeric_limits<std::size_t>::max() - size) {
    return false;
  }
  try {
    vm.machine->machine->memory.memcpy(address, source, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

} // namespace modengine::cvm
