#include "../src/cvm/riscv_vm.h"
#include "../src/cvm/tinycc_compiler.h"
#include "../src/scripting/script_runtime.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

int main() {
  std::string error;
  auto program = modengine::cvm::tinycc::compileSourceFile(
      EXAMPLE_DIR "/debug_overlay/main.c", error);
  if (!program) std::cerr << error << '\n';
  assert(program);
  std::ostringstream output;
  auto vm = std::make_shared<modengine::cvm::RiscvVm>(*program, output);
  std::vector<std::string> text;
  bool cameraAvailable = true;
  vm->setGuestDispatcher([&](auto& guest, std::uint32_t id, const auto& args) -> std::uint64_t {
    switch (id) {
    case 3:
      return args[0] == 12;
    case 38:
      return 42;
    case 59:
      return cameraAvailable ? (12u << 1) | 1 : 0;
    case 10: {
      assert(args[0] == 12 && args[1] == 1);
      const float position[] = {1.5f, -2.0f, 3.25f};
      std::uint8_t bytes[12];
      for (int i = 0; i < 3; ++i) {
        std::uint32_t bits;
        std::memcpy(&bits, &position[i], sizeof(bits));
        for (int j = 0; j < 4; ++j) bytes[i * 4 + j] = (bits >> (j * 8)) & 0xff;
      }
      if (!guest.writeMemory(args[5], bytes, sizeof(bytes)))
        throw std::runtime_error("invalid debug overlay result address");
      return 0;
    }
    case 71: {
      std::string message;
      std::uint8_t ch;
      for (std::size_t i = 0; i < 4096; ++i) {
        if (!guest.readMemory(args[0] + i, &ch, 1))
          throw std::runtime_error("invalid debug overlay text address");
        if (!ch) break;
        message.push_back(static_cast<char>(ch));
      }
      text.push_back(std::move(message));
      return 0;
    }
    default:
      throw std::runtime_error("unexpected debug overlay API call");
    }
  });
  modengine::scripting::ScriptRuntime runtime;
  runtime.setFuelPerTick(10000);
  runtime.create(vm);
  auto tick = runtime.tick();
  if (vm->faulted()) std::cerr << *vm->fault() << '\n';
  assert(tick.size() == 1 && tick[0].result == modengine::scripting::RunResult::Yielded);
  assert((text == std::vector<std::string>{
      "VM DEBUG | frame 42", "Camera ID: 12", "Camera XYZ (whole units): 1, -2, 3"}));
  text.clear();
  cameraAvailable = false;
  tick = runtime.tick();
  assert(tick.size() == 1 && tick[0].result == modengine::scripting::RunResult::Yielded);
  assert((text == std::vector<std::string>{"VM DEBUG | frame 42", "Camera: unavailable"}));
}
