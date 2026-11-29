#include "../src/scripting/host_binding.h"
#include "../src/scripting/example_engine_bindings.h"
#include "../src/scripting/example_program.h"
#include "../src/scripting/script_runtime.h"

#include <cassert>
#include <limits>
#include <sstream>
#include <stdexcept>

using namespace modengine::scripting;

struct ExampleApi {
  struct Position { float x, y, z; };
  int findCalls = 0;
  int positionCalls = 0;

  std::int32_t rootSceneId() { return 9; }
  bool gameobjExists(std::int32_t id) { return id == 42; }
  std::optional<std::int32_t> getGameObjectByName(std::string name, std::int32_t scene) {
    ++findCalls;
    if (name == "player" && scene == 9) return 42;
    return std::nullopt;
  }
  Position getGameObjectPos(std::int32_t id, bool world, const char*) {
    ++positionCalls;
    assert(id == 42 && world);
    return {1.0f, -2.5f, 0.0f};
  }
};

int main() {
  ScriptRuntime smokeRuntime;
  smokeRuntime.setFuelPerTick(5);
  std::ostringstream smokeOutput;
  const auto smokeId = createPrintExample(smokeRuntime, smokeOutput);
  assert(smokeOutput.str().empty());
  assert(smokeRuntime.tick()[0].result == RunResult::Yielded);
  assert(smokeOutput.str() == "Hello from the ModEngine VM!\n");
  assert(smokeRuntime.tick()[0].result == RunResult::Yielded);
  assert(smokeOutput.str() ==
         "Hello from the ModEngine VM!\nHello from the ModEngine VM!\n");
  assert(!smokeRuntime.get(smokeId)->halted());

  ScriptRuntime runtime;
  runtime.setFuelPerTick(2);
  const auto id = runtime.create({
    {Opcode::PushI32, 2}, {Opcode::PushI32, 3}, {Opcode::CallHost, 7},
    {Opcode::Yield}, {Opcode::Halt},
  });
  int calls = 0;
  bindHostFunction<std::int32_t, std::int32_t, std::int32_t>(
      *runtime.get(id), 7, [&calls](std::int32_t a, std::int32_t b) {
        ++calls;
        return a + b;
      });

  auto frame = runtime.tick();
  assert(frame.size() == 1 && frame[0].result == RunResult::OutOfFuel);
  assert(frame[0].instructionsExecuted == 2 && calls == 0);
  frame = runtime.tick();
  assert(frame.size() == 1 && frame[0].result == RunResult::Yielded);
  assert(frame[0].instructionsExecuted == 2 && calls == 1);
  assert(runtime.get(id)->stack().back() == 5);
  frame = runtime.tick();
  assert(frame.size() == 1 && frame[0].result == RunResult::Halted);
  assert(runtime.tick().empty());

  const auto paused = runtime.create({{Opcode::Nop}, {Opcode::Halt}});
  runtime.setFuelPerTick(0);
  assert(runtime.suspend(paused));
  assert(runtime.tick()[0].result == RunResult::Suspended);
  assert(runtime.tick().empty());
  assert(runtime.resume(paused));
  runtime.setFuelPerTick(1);
  assert(runtime.tick()[0].result == RunResult::OutOfFuel);
  assert(runtime.tick()[0].result == RunResult::Halted);

  const auto costly = runtime.create({{Opcode::PushI32, 4, 2}, {Opcode::Halt}});
  assert(runtime.tick()[0].result == RunResult::OutOfFuel);
  assert(runtime.get(costly)->programCounter() == 0);
  runtime.setFuelPerTick(2);
  assert(runtime.tick()[0].result == RunResult::OutOfFuel);
  assert(runtime.get(costly)->stack().back() == 4);
  assert(runtime.tick()[0].result == RunResult::Halted);
  runtime.setFuelPerTick(1);

  const auto async = runtime.create({{Opcode::CallHost, 1}, {Opcode::Halt}});
  runtime.get(async)->registerHost(1, [](Vm&, std::int32_t) {
    return HostResult::Yield;
  });
  assert(runtime.tick()[0].result == RunResult::Yielded);
  assert(runtime.tick().empty());
  assert(runtime.resume(async));
  assert(runtime.tick()[0].result == RunResult::Halted);

  const auto selfDestroy = runtime.create({{Opcode::CallHost, 1}});
  runtime.get(selfDestroy)->registerHost(1, [&runtime, selfDestroy](Vm&, std::int32_t) {
    assert(runtime.destroy(selfDestroy));
    return HostResult::Continue;
  });
  assert(runtime.tick()[0].result == RunResult::OutOfFuel);
  assert(runtime.get(selfDestroy) == nullptr && runtime.tick().empty());

  const auto parent = runtime.create({{Opcode::CallHost, 3}, {Opcode::Halt}});
  ScriptId child = 0;
  runtime.get(parent)->registerHost(3, [&runtime, &child, parent](Vm&, std::int32_t) {
    child = runtime.create({{Opcode::Halt}});
    assert(runtime.resume(parent));
    return HostResult::Continue;
  });
  frame = runtime.tick();
  assert(frame.size() == 1 && frame[0].id == parent && child != 0);
  frame = runtime.tick();
  assert(frame.size() == 2 && frame[0].id == child && frame[1].id == parent);
  assert(frame[0].result == RunResult::Halted && frame[1].result == RunResult::Halted);
  assert(runtime.tick().empty());

  const auto invalidBool = runtime.create({
    {Opcode::PushI32, 2}, {Opcode::CallHost, 2},
  });
  bindHostFunction<void, bool>(*runtime.get(invalidBool), 2, [](bool) {
    assert(false);
  });
  runtime.setFuelPerTick(2);
  assert(runtime.tick()[0].result == RunResult::Faulted);
  assert(runtime.get(invalidBool)->fault().value() == "invalid host function argument");

  const auto booleanResult = runtime.create({{Opcode::CallHost, 3}, {Opcode::Halt}});
  bindHostFunction<bool>(*runtime.get(booleanResult), 3, []() { return true; });
  assert(runtime.tick()[0].result == RunResult::Halted);
  assert(runtime.get(booleanResult)->stack().back() == 1);

  const auto overflow = runtime.create({
    {Opcode::PushI32, std::numeric_limits<std::int32_t>::max()},
    {Opcode::PushI32, 1}, {Opcode::AddI32},
  });
  runtime.setFuelPerTick(3);
  assert(runtime.tick()[0].result == RunResult::Faulted);
  assert(runtime.get(overflow)->fault().value() == "integer overflow");

  const auto throwing = runtime.create({{Opcode::CallHost, 1}});
  runtime.get(throwing)->registerHost(1, [](Vm&, std::int32_t) -> HostResult {
    throw std::runtime_error("failure");
  });
  assert(runtime.tick()[0].result == RunResult::Faulted);
  assert(runtime.get(throwing)->fault().value() == "host function threw: failure");

  const auto invalid = runtime.create({{static_cast<Opcode>(255)}});
  assert(runtime.tick()[0].result == RunResult::Faulted);
  assert(runtime.get(invalid)->fault().value() == "invalid opcode");

  Vm bounded({{Opcode::PushI32, 1}, {Opcode::PushI32, 2}}, {4, 1});
  assert(bounded.run(2) == RunResult::Faulted);
  std::uint8_t bytes[] = {7, 8};
  assert(bounded.writeMemory(2, bytes, 2));
  assert(!bounded.writeMemory(3, bytes, 2));

  ExampleApi api;
  Vm example({
    {Opcode::CallHost, 1},
    {Opcode::PushI32, 42}, {Opcode::CallHost, 2},
    {Opcode::PushI32, 0}, {Opcode::PushI32, 6}, {Opcode::PushI32, 9},
    {Opcode::CallHost, 3},
    {Opcode::PushI32, 42}, {Opcode::PushI32, 1}, {Opcode::PushI32, 16},
    {Opcode::CallHost, 4}, {Opcode::Halt},
  }, {32, 16});
  bindExampleEngineApi(example, api);
  const std::uint8_t name[] = {'p', 'l', 'a', 'y', 'e', 'r'};
  assert(example.writeMemory(0, name, sizeof(name)));
  assert(example.run(20) == RunResult::Halted);
  assert((example.stack() == std::vector<std::int32_t>{9, 1, 1, 42}));
  const std::uint8_t expectedPosition[] = {
    0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x20, 0xc0, 0x00, 0x00, 0x00, 0x00,
  };
  assert(std::equal(std::begin(expectedPosition), std::end(expectedPosition),
                    example.memory().begin() + 16));
  assert(api.findCalls == 1 && api.positionCalls == 1);

  Vm missing({{Opcode::PushI32, 0}, {Opcode::PushI32, 0},
              {Opcode::PushI32, 9}, {Opcode::CallHost, 3}, {Opcode::Halt}}, {16, 3});
  bindExampleEngineApi(missing, api);
  assert(missing.run(5) == RunResult::Halted);
  assert((missing.stack() == std::vector<std::int32_t>{0, 0}));

  Vm badAddress({{Opcode::PushI32, 42}, {Opcode::PushI32, 1},
                 {Opcode::PushI32, 5}, {Opcode::CallHost, 4}}, {16, 3});
  bindExampleEngineApi(badAddress, api);
  assert(badAddress.run(4) == RunResult::Faulted);
  assert(api.positionCalls == 1);

  Vm badObject({{Opcode::PushI32, 99}, {Opcode::PushI32, 1},
                {Opcode::PushI32, 0}, {Opcode::CallHost, 4}}, {16, 3});
  bindExampleEngineApi(badObject, api);
  assert(badObject.run(4) == RunResult::Faulted);
  assert(api.positionCalls == 1);

  Vm badName({{Opcode::PushI32, -1}, {Opcode::PushI32, 1},
              {Opcode::PushI32, 9}, {Opcode::CallHost, 3}}, {16, 3});
  bindExampleEngineApi(badName, api);
  assert(badName.run(4) == RunResult::Faulted);
  assert(api.findCalls == 2);
  return 0;
}
