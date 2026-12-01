#ifndef MODENGINE_BYTECODE_VM_H
#define MODENGINE_BYTECODE_VM_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace modengine::scripting {

class Vm;

enum class Opcode : std::uint8_t {
  Nop,
  PushI32,
  AddI32,
  SubI32,
  MulI32,
  DivI32,
  Pop,
  Jump,
  JumpIfZero,
  CallHost,
  Yield,
  Halt,
  LoadLocal,
  StoreLocal,
  LessI32,
  EqualI32,
  LoadMemoryI32,
  StoreMemoryI32,
};

struct Instruction {
  Opcode opcode;
  std::int32_t operand = 0;
  std::uint32_t cost = 1;
};

enum class HostResult {
  Continue,
  Yield,
  Fault,
};

enum class RunResult {
  OutOfFuel,
  Suspended,
  Yielded,
  Halted,
  Faulted,
};

struct VmLimits {
  std::size_t memoryBytes = 64 * 1024;
  std::size_t maxStackValues = 1024;
  std::size_t maxLocalValues = 1024;
};

class Vm {
public:
  using HostFunction = std::function<HostResult(Vm&, std::int32_t)>;

  explicit Vm(std::vector<Instruction> program, VmLimits limits = {})
      : program_(std::move(program)),
        limits_(limits),
        memory_(limits.memoryBytes, 0),
        locals_(limits.maxLocalValues, 0) {}

  virtual ~Vm() = default;

  virtual void registerHost(std::int32_t id, HostFunction function) {
    if (id < 0) {
      return;
    }
    hosts_[id] = std::move(function);
  }

  virtual RunResult run(std::uint64_t fuel) {
    if (fault_) {
      return RunResult::Faulted;
    }
    if (halted_) {
      return RunResult::Halted;
    }
    if (suspended_) {
      return RunResult::Suspended;
    }
    if (suspendRequested_) {
      suspended_ = true;
      suspendRequested_ = false;
      return RunResult::Suspended;
    }

    while (fuel > 0) {
      if (suspendRequested_) {
        suspended_ = true;
        suspendRequested_ = false;
        return RunResult::Suspended;
      }

      if (programCounter_ >= program_.size()) {
        fault("program counter left bytecode");
        return RunResult::Faulted;
      }

      const Instruction& instruction = program_[programCounter_++];
      if (instruction.cost == 0) {
        fault("instruction has zero cost");
        return RunResult::Faulted;
      }
      if (instruction.cost > fuel) {
        --programCounter_;
        return RunResult::OutOfFuel;
      }
      fuel -= instruction.cost;
      ++instructionsExecuted_;

      switch (instruction.opcode) {
      case Opcode::Nop:
        break;
      case Opcode::PushI32:
        if (!push(instruction.operand)) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::AddI32:
        if (!binary([](std::int64_t left, std::int64_t right) {
              return left + right;
            })) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::SubI32:
        if (!binary([](std::int64_t left, std::int64_t right) {
              return left - right;
            })) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::MulI32:
        if (!binary([](std::int64_t left, std::int64_t right) {
              return left * right;
            })) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::DivI32:
        if (stack_.size() < 2) {
          fault("division requires two stack values");
          return RunResult::Faulted;
        }
        if (stack_.back() == 0) {
          fault("division by zero");
          return RunResult::Faulted;
        }
        if (stack_[stack_.size() - 2] == std::numeric_limits<std::int32_t>::min() &&
            stack_.back() == -1) {
          fault("integer overflow");
          return RunResult::Faulted;
        }
        stack_[stack_.size() - 2] /= stack_.back();
        stack_.pop_back();
        break;
      case Opcode::Pop:
        if (stack_.empty()) {
          fault("pop requires a stack value");
          return RunResult::Faulted;
        }
        stack_.pop_back();
        break;
      case Opcode::Jump:
        if (!jump(instruction.operand)) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::JumpIfZero:
        if (stack_.empty()) {
          fault("conditional jump requires a stack value");
          return RunResult::Faulted;
        }
        if (stack_.back() == 0) {
          if (!jump(instruction.operand)) {
            return RunResult::Faulted;
          }
        }
        stack_.pop_back();
        break;
      case Opcode::CallHost:
        if (!callHost(instruction.operand)) {
          return RunResult::Faulted;
        }
        if (suspended_) {
          return RunResult::Yielded;
        }
        break;
      case Opcode::Yield:
        return RunResult::Yielded;
      case Opcode::Halt:
        halted_ = true;
        return RunResult::Halted;
      case Opcode::LoadLocal:
        if (instruction.operand < 0 ||
            static_cast<std::size_t>(instruction.operand) >= locals_.size()) {
          fault("local index out of bounds");
          return RunResult::Faulted;
        }
        if (!push(locals_[static_cast<std::size_t>(instruction.operand)])) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::StoreLocal:
        if (instruction.operand < 0 ||
            static_cast<std::size_t>(instruction.operand) >= locals_.size()) {
          fault("local index out of bounds");
          return RunResult::Faulted;
        }
        if (stack_.empty()) {
          fault("store local requires a stack value");
          return RunResult::Faulted;
        }
        locals_[static_cast<std::size_t>(instruction.operand)] = stack_.back();
        stack_.pop_back();
        break;
      case Opcode::LessI32:
        if (!binary([](std::int64_t left, std::int64_t right) {
              return static_cast<std::int64_t>(left < right);
            })) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::EqualI32:
        if (!binary([](std::int64_t left, std::int64_t right) {
              return static_cast<std::int64_t>(left == right);
            })) {
          return RunResult::Faulted;
        }
        break;
      case Opcode::LoadMemoryI32: {
        if (stack_.empty()) {
          fault("memory load requires an address");
          return RunResult::Faulted;
        }
        const auto address = stack_.back();
        if (address < 0 || static_cast<std::size_t>(address) > memory_.size() ||
            memory_.size() - static_cast<std::size_t>(address) < 4) {
          fault("memory load out of bounds");
          return RunResult::Faulted;
        }
        std::uint32_t bits = 0;
        for (std::size_t i = 0; i < 4; ++i) {
          bits |= static_cast<std::uint32_t>(memory_[static_cast<std::size_t>(address) + i]) << (8 * i);
        }
        const std::int64_t value = bits <= 0x7fffffffU
            ? static_cast<std::int64_t>(bits) : static_cast<std::int64_t>(bits) - 0x100000000LL;
        stack_.back() = static_cast<std::int32_t>(value);
        break;
      }
      case Opcode::StoreMemoryI32: {
        if (stack_.size() < 2) {
          fault("memory store requires an address and value");
          return RunResult::Faulted;
        }
        const auto address = stack_[stack_.size() - 2];
        if (address < 0 || static_cast<std::size_t>(address) > memory_.size() ||
            memory_.size() - static_cast<std::size_t>(address) < 4) {
          fault("memory store out of bounds");
          return RunResult::Faulted;
        }
        const auto bits = static_cast<std::uint32_t>(stack_.back());
        for (std::size_t i = 0; i < 4; ++i) {
          memory_[static_cast<std::size_t>(address) + i] = static_cast<std::uint8_t>(bits >> (8 * i));
        }
        stack_.pop_back();
        stack_.pop_back();
        break;
      }
      default:
        fault("invalid opcode");
        return RunResult::Faulted;
      }

      if (suspended_) {
        return RunResult::Suspended;
      }
    }

    return RunResult::OutOfFuel;
  }

  virtual void requestSuspend() {
    suspendRequested_ = true;
  }

  virtual void resume() {
    suspended_ = false;
    suspendRequested_ = false;
  }

  virtual bool halted() const {
    return halted_;
  }

  virtual bool faulted() const {
    return fault_.has_value();
  }

  virtual bool suspended() const {
    return suspended_;
  }

  virtual const std::optional<std::string>& fault() const {
    return fault_;
  }

  virtual std::size_t programCounter() const {
    return programCounter_;
  }

  const std::vector<std::int32_t>& stack() const {
    return stack_;
  }

  bool pushValue(std::int32_t value) {
    return push(value);
  }

  bool canPushValue() const {
    return stack_.size() < limits_.maxStackValues;
  }

  void fail(std::string message) {
    fault(std::move(message));
  }

  std::optional<std::int32_t> popValue() {
    if (stack_.empty()) {
      return std::nullopt;
    }
    const std::int32_t value = stack_.back();
    stack_.pop_back();
    return value;
  }

  virtual const std::vector<std::uint8_t>& memory() const {
    return memory_;
  }

  virtual std::size_t memorySize() const {
    return memory_.size();
  }

  virtual bool readMemory(std::size_t address, std::uint8_t* destination,
                  std::size_t size) const {
    if (destination == nullptr || address > memory_.size() ||
        size > memory_.size() - address) {
      return false;
    }
    std::copy(memory_.begin() + static_cast<std::ptrdiff_t>(address),
              memory_.begin() + static_cast<std::ptrdiff_t>(address + size),
              destination);
    return true;
  }

  virtual bool writeMemory(std::size_t address, const std::uint8_t* source,
                   std::size_t size) {
    if (source == nullptr || address > memory_.size() ||
        size > memory_.size() - address) {
      return false;
    }
    std::copy(source, source + size,
              memory_.begin() + static_cast<std::ptrdiff_t>(address));
    return true;
  }

  virtual std::uint64_t instructionsExecuted() const {
    return instructionsExecuted_;
  }

private:
  template <typename Operation>
  bool binary(Operation operation) {
    if (stack_.size() < 2) {
      fault("binary operation requires two stack values");
      return false;
    }

    const std::int64_t result = operation(stack_[stack_.size() - 2], stack_.back());
    if (result < std::numeric_limits<std::int32_t>::min() ||
        result > std::numeric_limits<std::int32_t>::max()) {
      fault("integer overflow");
      return false;
    }
    stack_.pop_back();
    stack_.back() = static_cast<std::int32_t>(result);
    return true;
  }

  bool push(std::int32_t value) {
    if (stack_.size() >= limits_.maxStackValues) {
      fault("stack limit exceeded");
      return false;
    }
    stack_.push_back(value);
    return true;
  }

  bool jump(std::int32_t offset) {
    const auto target = static_cast<std::int64_t>(programCounter_) + offset;
    if (target < 0 || static_cast<std::uint64_t>(target) >= program_.size()) {
      fault("jump left bytecode");
      return false;
    }
    programCounter_ = static_cast<std::size_t>(target);
    return true;
  }

  bool callHost(std::int32_t id) {
    const auto found = hosts_.find(id);
    if (found == hosts_.end() || !found->second) {
      fault("unknown host function");
      return false;
    }

    const HostFunction function = found->second;
    HostResult result;
    try {
      result = function(*this, id);
    } catch (const std::exception& error) {
      fault(std::string("host function threw: ") + error.what());
      return false;
    } catch (...) {
      fault("host function threw");
      return false;
    }
    if (fault_) {
      return false;
    }
    if (result == HostResult::Fault) {
      fault("host function failed");
      return false;
    }
    if (result == HostResult::Yield) {
      suspended_ = true;
    }
    return true;
  }

  void fault(std::string message) {
    fault_ = std::move(message);
  }

  std::vector<Instruction> program_;
  VmLimits limits_;
  std::vector<std::uint8_t> memory_;
  std::vector<std::int32_t> locals_;
  std::vector<std::int32_t> stack_;
  std::unordered_map<std::int32_t, HostFunction> hosts_;
  std::size_t programCounter_ = 0;
  std::uint64_t instructionsExecuted_ = 0;
  bool suspendRequested_ = false;
  bool suspended_ = false;
  bool halted_ = false;
  std::optional<std::string> fault_;
};

} // namespace modengine::scripting

#endif
