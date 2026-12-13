#include "./script_runtime.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <utility>

namespace modengine::scripting {
namespace {

std::filesystem::path snapshotPath(const std::string& directory, std::uint64_t id) {
  return std::filesystem::path(directory) / (std::to_string(id) + ".bin");
}

void removeDormantIndex(ScriptRuntime& runtime, std::uint64_t id) {
  const auto found = runtime.dormantScripts.find(id);
  if (found == runtime.dormantScripts.end()) {
    return;
  }
  for (const auto& event : found->second.waitingEvents) {
    auto events = runtime.dormantByEvent.find(event);
    if (events == runtime.dormantByEvent.end()) {
      continue;
    }
    events->second.erase(id);
    if (events->second.empty()) {
      runtime.dormantByEvent.erase(events);
    }
  }
  runtime.dormantScripts.erase(found);
}

void addDormantIndex(
    ScriptRuntime& runtime, const cvm::RiscvVm& vm,
    const std::string& path) {
  removeDormantIndex(runtime, vm.scriptId);
  runtime.dormantScripts.emplace(
      vm.scriptId,
      DormantScript{
          .id = vm.scriptId,
          .snapshotPath = path,
          .waitingEvents = vm.waitingEvents,
          .waitingUntil = vm.waitingUntil,
          .waitingOnRealtime = vm.waitingOnRealtime,
      });
  for (const auto& event : vm.waitingEvents) {
    runtime.dormantByEvent[event].insert(vm.scriptId);
  }
}

std::ostream& runtimeOutput(ScriptRuntime& runtime) {
  return runtime.output ? *runtime.output : std::cerr;
}

bool restoreDormant(
    ScriptRuntime& runtime, std::uint64_t id, std::ostream& output,
    std::optional<std::string> event) {
  const auto dormant = runtime.dormantScripts.find(id);
  if (dormant == runtime.dormantScripts.end()) {
    return false;
  }

  std::string error;
  auto vm = cvm::loadFromFile(dormant->second.snapshotPath, output, error);
  if (!vm) {
    std::cerr << "script runtime: failed to wakeup CVM script "
              << id << ": " << error << std::endl;
    return false;
  }
  if (vm->scriptId != id) {
    std::cerr << "script runtime: CVM snapshot script ID does not match "
              << id << std::endl;
    return false;
  }

  vm->isSuspended = false;
  vm->suspendRequested = false;
  vm->hibernateRequested = false;
  vm->realtimeSeconds = runtime.realtimeSeconds;
  vm->gameTimeSeconds = runtime.gameTimeSeconds;
  vm->waitingEvents.clear();
  vm->waitingUntil = std::nullopt;
  vm->triggeredEvent = std::move(event);

  runtime.nextId = std::max(runtime.nextId, id + 1);
  const auto path = dormant->second.snapshotPath;
  runtime.scripts.emplace(id, std::move(vm));
  runtime.ready.push_back(id);
  removeDormantIndex(runtime, id);

  std::error_code removeError;
  std::filesystem::remove(path, removeError);
  if (removeError) {
    std::cerr << "script runtime: CVM " << id
              << " woke up but snapshot could not be removed: "
              << removeError.message() << std::endl;
  }
  return true;
}

} // namespace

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
  vm.hibernateRequested = false;
  vm.waitingEvents.clear();
  vm.triggeredEvent = std::nullopt;
  vm.waitingUntil = std::nullopt;

  if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
    runtime.ready.push_back(id);
  }
  return true;
}

bool sleep(ScriptRuntime& runtime, std::uint64_t id, const std::string& directory) {
  const auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second) {
    std::cerr << "script runtime: cannot sleep missing CVM script "
              << id << std::endl;
    return false;
  }
  if (found->second->isHalted || found->second->error) {
    std::cerr << "script runtime: cannot sleep halted or faulted CVM script "  << id << std::endl;
    return false;
  }

  auto& vm = *found->second;
  const bool wasSuspended = vm.isSuspended;
  const bool wasSuspendRequested = vm.suspendRequested;
  vm.isSuspended = true;
  vm.suspendRequested = false;

  try {
    const std::filesystem::path directoryPath(directory);
    std::filesystem::create_directories(directoryPath);
    const auto path = snapshotPath(directory, id);
    const auto temporaryPath = path.string() + ".tmp";

    std::error_code removeError;
    std::filesystem::remove(temporaryPath, removeError);
    std::string error;
    if (!cvm::saveToFile(vm, temporaryPath, error)) {
      std::cerr << "script runtime: failed to sleep CVM script "  << id << ": " << error << std::endl;
      vm.isSuspended = wasSuspended;
      vm.suspendRequested = wasSuspendRequested;
      return false;
    }

    std::error_code renameError;
    std::filesystem::rename(temporaryPath, path, renameError);
    if (renameError) {
      std::cerr << "script runtime: could not install CVM snapshot for "
                << id << ": " << renameError.message() << std::endl;
      vm.isSuspended = wasSuspended;
      vm.suspendRequested = wasSuspendRequested;
      return false;
    }

    runtime.hibernationDirectory = directory;
    addDormantIndex(runtime, vm, path.string());
    runtime.ready.erase(std::remove(runtime.ready.begin(), runtime.ready.end(), id), runtime.ready.end());
    runtime.scripts.erase(found);
    return true;
  } catch (const std::exception& exception) {
    vm.isSuspended = wasSuspended;
    vm.suspendRequested = wasSuspendRequested;
    std::cerr << "script runtime: failed to sleep CVM script "
              << id << ": " << exception.what() << std::endl;
    return false;
  }
}

bool wakeup(ScriptRuntime& runtime, std::uint64_t id, const std::string& directory) {
  if (runtime.scripts.find(id) != runtime.scripts.end()) {
    std::cerr << "script runtime: CVM script is already resident "
              << id << std::endl;
    return false;
  }

  const auto path = snapshotPath(directory, id);
  if (runtime.dormantScripts.find(id) == runtime.dormantScripts.end()) {
    runtime.dormantScripts.emplace(
        id, DormantScript{.id = id, .snapshotPath = path.string()});
  }
  if (!restoreDormant(runtime, id, runtimeOutput(runtime), std::nullopt)) {
    return false;
  }
  runtime.nextId = std::max(runtime.nextId, id + 1);
  return true;
}

std::size_t sleepAll(ScriptRuntime& runtime, const std::string& directory) {
  std::vector<std::uint64_t> ids;
  ids.reserve(runtime.scripts.size());
  for (const auto& [id, vm] : runtime.scripts) {
    if (vm) {
      ids.push_back(id);
    }
  }

  std::size_t count = 0;
  for (const auto id : ids) {
    if (sleep(runtime, id, directory)) {
      ++count;
    }
  }
  return count;
}

std::size_t wakeupAll(ScriptRuntime& runtime, const std::string& directory) {
  std::vector<std::uint64_t> ids;
  ids.reserve(runtime.dormantScripts.size());
  for (const auto& [id, dormant] : runtime.dormantScripts) {
    ids.push_back(id);
  }

  std::size_t count = 0;
  for (const auto id : ids) {
    if (wakeup(runtime, id, directory)) {
      ++count;
    }
  }
  return count;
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
  const auto dormant = runtime.dormantByEvent.find(event);
  if (dormant == runtime.dormantByEvent.end()) {
    return;
  }
  const auto ids = std::vector<std::uint64_t>(
      dormant->second.begin(), dormant->second.end());
  for (const auto id : ids) {
    restoreDormant(runtime, id, runtimeOutput(runtime), event);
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
    if (vm->waitingUntil && (vm->waitingOnRealtime ? realtimeSeconds : gameTimeSeconds) >= *vm->waitingUntil) {
      vm->waitingUntil = std::nullopt;
      vm->isSuspended = false;
      vm->suspendRequested = false;
      if (std::find(runtime.ready.begin(), runtime.ready.end(), id) == runtime.ready.end()) {
        runtime.ready.push_back(id);
      }
    }
  }

  std::vector<std::uint64_t> dormantToWake;
  for (const auto& [id, dormant] : runtime.dormantScripts) {
    if (dormant.waitingUntil &&
        (dormant.waitingOnRealtime ? realtimeSeconds : gameTimeSeconds) >=
            *dormant.waitingUntil) {
      dormantToWake.push_back(id);
    }
  }
  for (const auto id : dormantToWake) {
    restoreDormant(runtime, id, runtimeOutput(runtime), std::nullopt);
  }
}

std::vector<ScriptTick> tick(ScriptRuntime& runtime, double realtimeSeconds, double gameTimeSeconds) {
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

    if (vm->hibernateRequested) {
      if (!sleep(runtime, id, runtime.hibernationDirectory)) {
        vm->hibernateRequested = false;
        vm->isSuspended = false;
        if (std::find(runtime.ready.begin(), runtime.ready.end(), id) ==
            runtime.ready.end()) {
          runtime.ready.push_back(id);
        }
      }
      continue;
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
