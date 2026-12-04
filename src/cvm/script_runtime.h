#ifndef MODENGINE_SCRIPT_RUNTIME_H
#define MODENGINE_SCRIPT_RUNTIME_H

#include "./riscv_vm.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <unordered_map>
#include <vector>

namespace modengine::scripting {

struct ScriptRuntime {
  std::uint64_t nextId = 1;
  std::unordered_map<std::uint64_t, std::shared_ptr<cvm::RiscvVm>> scripts;
  std::deque<std::uint64_t> ready;
  bool ticking = false;
  std::uint64_t fuelPerTick = 1000;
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
std::vector<ScriptTick> tick(ScriptRuntime& runtime);

}

#endif
