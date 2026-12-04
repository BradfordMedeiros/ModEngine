#include "./script_runtime.h"

#include <algorithm>
#include <iostream>
#include <utility>

namespace modengine::scripting {

std::uint64_t create(ScriptRuntime& runtime, std::shared_ptr<cvm::RiscvVm> vm) {
  if (!vm) {
    return 0;
  }
  const std::uint64_t id = runtime.nextId++;
  runtime.scripts.emplace(id, std::move(vm));
  runtime.ready.push_back(id);
  return id;
}

bool destroy(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end()) {
    return false;
  }
  cvm::requestSuspend(*found->second);
  runtime.scripts.erase(found);
  return true;
}

bool suspend(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second) {
    return false;
  }
  cvm::requestSuspend(*found->second);
  return true;
}

bool resume(ScriptRuntime& runtime, std::uint64_t id) {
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

std::vector<ScriptTick> tick(ScriptRuntime& runtime) {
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
    for (const auto& scriptTick : results) {
      if (scriptTick.result == RunResult::Faulted) {
        const auto found = runtime.scripts.find(scriptTick.id);
        std::cerr << "script " << scriptTick.id << " faulted: "
                  << (found != runtime.scripts.end() && found->second && found->second->error
                          ? *found->second->error : "unknown error") << std::endl;
      }
    }
    return results;
  } catch (...) {
    runtime.ticking = false;
    throw;
  }
}

}
