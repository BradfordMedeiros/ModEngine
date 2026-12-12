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
  vm->scriptId = id;
  vm->realtimeSeconds = runtime.realtimeSeconds;
  vm->gameTimeSeconds = runtime.gameTimeSeconds;
  runtime.scripts.emplace(id, std::move(vm));
  runtime.ready.push_back(id);
  return id;
}

bool destroy(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end()) {
    return false;
  }
  cvm::RiscvVm& vm = *found -> second;
  vm.suspendRequested = true;
  runtime.scripts.erase(found);
  return true;
}

bool suspend(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second) {
    return false;
  }
  cvm::RiscvVm& vm = *found -> second;
  vm.suspendRequested = true;
  return true;
}

bool resume(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second ||
      found->second->isHalted || found->second->error) {
    return false;
  }

  cvm::RiscvVm& vm = *found -> second;

  vm.isSuspended = false;
  vm.suspendRequested = false;
  vm.waitingEvents.clear();
  vm.triggeredEvent = std::nullopt;
  vm.waitingUntil = std::nullopt;

  if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
    runtime.ready.push_back(id);
  }
  return true;
}

void publishEvent(ScriptRuntime& runtime, const std::string& event) {
  for (const auto& [id, vm] : runtime.scripts) {
    if (vm && std::find(vm->waitingEvents.begin(), vm->waitingEvents.end(), event) != vm->waitingEvents.end()) {
      vm->waitingEvents.clear();
      vm->triggeredEvent = event;
      vm->waitingUntil = std::nullopt;
      vm->isSuspended = false;
      vm->suspendRequested = false;
      if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
        runtime.ready.push_back(id);
      }
    }
  }
}

void setTime(ScriptRuntime& runtime, double realtimeSeconds, double gameTimeSeconds) {
  runtime.realtimeSeconds = realtimeSeconds;
  runtime.gameTimeSeconds = gameTimeSeconds;

  for (const auto& [id, vm] : runtime.scripts) {
    if (!vm) {
      continue;
    }
    vm->realtimeSeconds = realtimeSeconds;
    vm->gameTimeSeconds = gameTimeSeconds;
    if (vm->waitingUntil &&
        (vm->waitingOnRealtime ? realtimeSeconds : gameTimeSeconds) >= *vm->waitingUntil) {
      vm->waitingUntil = std::nullopt;
      vm->isSuspended = false;
      vm->suspendRequested = false;
      if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
        runtime.ready.push_back(id);
      }
    }
  }
}

std::vector<ScriptTick> tick(
    ScriptRuntime& runtime, double realtimeSeconds, double gameTimeSeconds) {
  setTime(runtime, realtimeSeconds, gameTimeSeconds);
  auto current = std::move(runtime.ready);
  runtime.ready.clear();
  std::vector<ScriptTick> results;
  results.reserve(current.size());
  std::vector<std::uint64_t> vmsToRemove;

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
    if (vm->isHalted || result == RunResult::Faulted) {
      vmsToRemove.push_back(id);
    }

    auto remaining = runtime.scripts.find(id);
    if (remaining != runtime.scripts.end() && remaining->second && !vm->isSuspended && (result == RunResult::OutOfFuel || result == RunResult::Yielded)) {
      if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
        runtime.ready.push_back(id);
      }
    } else {
      runtime.ready.erase(std::remove(runtime.ready.begin(), runtime.ready.end(), id), runtime.ready.end());
    }
  }
  for (auto& scriptTick : results) {
    if (scriptTick.result == RunResult::Faulted) {
      const auto found = runtime.scripts.find(scriptTick.id);
      std::cerr << "script " << scriptTick.id << " faulted: " << (found != runtime.scripts.end() && found->second && found->second->error ? *found->second->error : "unknown error") << std::endl;
    }
  }
  for (auto id : vmsToRemove) {
    std::cout << "script runtime: remove id: " << id << std::endl;
    runtime.scripts.erase(id);
  }
  return results;
}

}
