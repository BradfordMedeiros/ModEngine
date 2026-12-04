#ifndef MODENGINE_SCRIPT_RUNTIME_H
#define MODENGINE_SCRIPT_RUNTIME_H

#include "./riscv_vm.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace modengine::scripting {


struct ScriptRuntime {
  std::uint64_t nextId = 1;
  std::unordered_map<std::uint64_t, std::shared_ptr<cvm::RiscvVm>> scripts;
  std::deque<std::uint64_t> ready;
  bool ticking = false;
  std::uint64_t fuelPerTick = 1000;
};

inline std::uint64_t create(ScriptRuntime& runtime, std::shared_ptr<cvm::RiscvVm> vm) {
  if (!vm) {
    return 0;
  }
  const std::uint64_t id = runtime.nextId++;
  runtime.scripts.emplace(id, std::move(vm));
  runtime.ready.push_back(id);
  return id;
}

inline bool destroy(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end()) {
    return false;
  }
  cvm::requestSuspend(*found->second);
  runtime.scripts.erase(found);
  return true;
}

inline bool suspend(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second) {
    return false;
  }
  cvm::requestSuspend(*found->second);
  return true;
}

inline bool resume(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second ||
      found->second->isHalted || found->second->error) {
    return false;
  }
  cvm::resume(*found->second);
  if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
    runtime.ready.push_back(id);
  }
  return true;
}


struct ScriptTick {
  std::uint64_t id;
  RunResult result;
  std::uint64_t instructionsExecuted;
};

inline std::vector<ScriptTick> tick(ScriptRuntime& runtime) {
  if (runtime.ticking) {
    return {};
  }
  runtime.ticking = true;
  try {
    auto current = std::move(runtime.ready);
    runtime.ready.clear();
    std::vector<ScriptTick> results;
    results.reserve(current.size());

    while (!current.empty()) {
      const std::uint64_t id = current.front();
      current.pop_front();
      runtime.ready.erase(std::remove(runtime.ready.begin(), runtime.ready.end(), id), runtime.ready.end());

      const auto found = runtime.scripts.find(id);
      if (found == runtime.scripts.end()) {
        continue;
      }

      const auto vm = found->second;
      const auto before = vm->instructions;
      const RunResult result = cvm::run(*vm, runtime.fuelPerTick);
      results.push_back(ScriptTick{id, result, vm->instructions - before});

      const auto remaining = runtime.scripts.find(id);
      if (remaining != runtime.scripts.end() && remaining->second && !vm->isSuspended &&
          (result == RunResult::OutOfFuel || result == RunResult::Yielded)) {
        if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
          runtime.ready.push_back(id);
        }
      } else {
        runtime.ready.erase(std::remove(runtime.ready.begin(), runtime.ready.end(), id), runtime.ready.end());
      }
    }
    runtime.ticking = false;
    return results;
  } catch (...) {
    runtime.ticking = false;
    throw;
  }
}

}

#endif
