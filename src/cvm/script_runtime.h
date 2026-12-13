#ifndef MODENGINE_SCRIPT_RUNTIME_H
#define MODENGINE_SCRIPT_RUNTIME_H

#include "./riscv_vm.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace modengine::scripting {

struct ScriptRuntime {
  std::uint64_t nextId = 1;
  std::unordered_map<std::uint64_t, std::shared_ptr<cvm::RiscvVm>> scripts;
  std::deque<std::uint64_t> ready;
  std::uint64_t fuelPerTick = 1000;
  double realtimeSeconds = 0.0;
  double gameTimeSeconds = 0.0;
};

struct ScriptTick {
  std::uint64_t id;
  RunResult result;
  std::uint64_t instructionsExecuted;
};

std::uint64_t create(ScriptRuntime& runtime, std::shared_ptr<cvm::RiscvVm> vm);
bool destroy(ScriptRuntime& runtime, std::uint64_t id);
bool suspend(ScriptRuntime& runtime, std::uint64_t id);
bool resume(ScriptRuntime& runtime, std::uint64_t id);
bool sleep(ScriptRuntime& runtime, std::uint64_t id, const std::string& directory);
bool wakeup(ScriptRuntime& runtime, std::uint64_t id, const std::string& directory, std::ostream& output);
void publishEvent(ScriptRuntime& runtime, const std::string& event);
void setTime(ScriptRuntime& runtime, double realtimeSeconds, double gameTimeSeconds);
std::vector<ScriptTick> tick(
    ScriptRuntime& runtime, double realtimeSeconds, double gameTimeSeconds);

}

#endif
