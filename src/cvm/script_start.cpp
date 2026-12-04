#include "./script_start.h"

#include "../cscript/cscript_binding.h"
#include "./engine_api_bindings.h"
#include "./script_runtime.h"

#include <cstddef>
#include <exception>
#include <fstream>
#include <memory>
#include <utility>

namespace modengine::cvm {
namespace {

bool startProgram(scripting::ScriptRuntime& runtime, CustomApiBindings& api,
                  std::string program, int memoryBytes, std::ostream& output,
                  std::string& error) {
  try {
    if (memoryBytes < 4096) {
      error = "C VM memory limit must be at least 4096 bytes";
      return false;
    }
    scripting::VmLimits limits;
    limits.memoryBytes = static_cast<std::size_t>(memoryBytes);
    auto vm = std::make_shared<RiscvVm>();
    init(*vm, std::move(program), output, limits);
    bindEngineApi(*vm, api);
    scripting::create(runtime, std::move(vm));
    return true;
  } catch (const std::exception& exception) {
    error = "could not start C VM program: " + std::string(exception.what());
    return false;
  }
}

}

bool startScripts(scripting::ScriptRuntime& runtime, CustomApiBindings& api,
                  const std::string& programPath, std::optional<std::string> compiledProgram,
                  int memoryBytes, std::ostream& output, std::string& error) {
  error.clear();
  if (!programPath.empty()) {
    std::ifstream vmFile(programPath, std::ios::binary);
    vmFile.seekg(0, std::ios::end);
    const auto length = vmFile.tellg();
    if (length <= 0 || length > 16 * 1024 * 1024) {
      error = "could not load VM program " + programPath + ": invalid file size";
      return false;
    }
    vmFile.seekg(0);
    std::string program(static_cast<std::size_t>(length), '\0');
    if (!vmFile.read(program.data(), length)) {
      error = "could not read VM program " + programPath;
      return false;
    }
    if (!startProgram(runtime, api, std::move(program), memoryBytes, output, error)) {
      return false;
    }
  }
  if (compiledProgram &&
      !startProgram(runtime, api, std::move(*compiledProgram), memoryBytes, output, error)) {
    return false;
  }
  return true;
}

}
