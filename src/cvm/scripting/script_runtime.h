#ifndef MODENGINE_SCRIPT_RUNTIME_H
#define MODENGINE_SCRIPT_RUNTIME_H

#include "bytecode_vm.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace modengine::scripting {

using ScriptId = std::uint64_t;

struct ScriptTick {
  ScriptId id;
  RunResult result;
  std::uint64_t instructionsExecuted;
};

class ScriptRuntime {
public:
  void setFuelPerTick(std::uint64_t fuel) {
    fuelPerTick_ = fuel;
  }

  std::uint64_t fuelPerTick() const {
    return fuelPerTick_;
  }

  ScriptId create(std::vector<Instruction> program, VmLimits limits = {}) {
    return create(std::make_shared<Vm>(std::move(program), limits));
  }

  ScriptId create(std::shared_ptr<Vm> vm) {
    if (!vm) {
      return 0;
    }
    const ScriptId id = nextId_++;
    scripts_.emplace(id, std::move(vm));
    ready_.push_back(id);
    return id;
  }

  bool destroy(ScriptId id) {
    const auto found = scripts_.find(id);
    if (found == scripts_.end()) return false;
    found->second->requestSuspend();
    scripts_.erase(found);
    return true;
  }

  Vm* get(ScriptId id) {
    const auto found = scripts_.find(id);
    return found == scripts_.end() ? nullptr : found->second.get();
  }

  const Vm* get(ScriptId id) const {
    const auto found = scripts_.find(id);
    return found == scripts_.end() ? nullptr : found->second.get();
  }

  bool suspend(ScriptId id) {
    Vm* vm = get(id);
    if (vm == nullptr) {
      return false;
    }
    vm->requestSuspend();
    return true;
  }

  bool resume(ScriptId id) {
    Vm* vm = get(id);
    if (vm == nullptr || vm->halted() || vm->faulted()) {
      return false;
    }

    vm->resume();
    enqueueIfMissing(id);
    return true;
  }

  std::vector<ScriptTick> tick() {
    if (ticking_) {
      return {};
    }
    struct TickGuard {
      bool& ticking;
      explicit TickGuard(bool& value) : ticking(value) { ticking = true; }
      ~TickGuard() { ticking = false; }
    } guard(ticking_);
    auto current = std::move(ready_);
    ready_.clear();
    std::vector<ScriptTick> results;
    results.reserve(current.size());

    while (!current.empty()) {
      const ScriptId id = current.front();
      current.pop_front();
      ready_.erase(std::remove(ready_.begin(), ready_.end(), id), ready_.end());

      const auto found = scripts_.find(id);
      if (found == scripts_.end()) {
        continue;
      }

      const auto vm = found->second;
      const auto before = vm->instructionsExecuted();
      const RunResult result = vm->run(fuelPerTick_);
      results.push_back(ScriptTick {
        id,
        result,
        vm->instructionsExecuted() - before,
      });

      if (get(id) != nullptr && !vm->suspended() &&
          (result == RunResult::OutOfFuel || result == RunResult::Yielded)) {
        enqueueIfMissing(id);
      } else {
        ready_.erase(std::remove(ready_.begin(), ready_.end(), id), ready_.end());
      }
    }

    return results;
  }

private:
  void enqueueIfMissing(ScriptId id) {
    if (std::find(ready_.begin(), ready_.end(), id) == ready_.end()) {
      ready_.push_back(id);
    }
  }

  ScriptId nextId_ = 1;
  std::unordered_map<ScriptId, std::shared_ptr<Vm>> scripts_;
  std::deque<ScriptId> ready_;
  bool ticking_ = false;
  std::uint64_t fuelPerTick_ = 1000;
};

} // namespace modengine::scripting

#endif
