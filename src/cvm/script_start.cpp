#include "./script_start.h"

#include "../cscript/cscript_binding.h"
#include "./script_runtime.h"

#include <cstddef>
#include <exception>
#include <fstream>
#include <memory>
#include <utility>

extern CustomApiBindings* mainApi;

namespace modengine::cvm {
namespace {

bool startProgram(scripting::ScriptRuntime& runtime, std::string compiledProgram, int memoryBytes, std::ostream& output, std::string& error) {
  try {
    if (memoryBytes < 4096) {
      error = "C VM memory limit must be at least 4096 bytes";
      return false;
    }
    scripting::VmLimits limits;
    limits.memoryBytes = static_cast<std::size_t>(memoryBytes);
    auto vm = std::make_shared<RiscvVm>();
    init(*vm, std::move(compiledProgram), output, limits);

    scripting::create(runtime, std::move(vm));
    return true;
  } catch (const std::exception& exception) {
    error = "could not start C VM program: " + std::string(exception.what());
    return false;
  }
}

}


uint64_t startVm(std::string& binary){
  modengine::scripting::VmLimits limits;
  limits.memoryBytes = 128 * 1024;
  auto vm = std::make_shared<modengine::cvm::RiscvVm>();
  modengine::cvm::init(*vm, std::move(binary), std::cout, limits);
  auto id = modengine::scripting::create(*mainApi->scriptRuntime, vm);
  return id;
}


bool startScripts(scripting::ScriptRuntime& runtime,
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
    if (!startProgram(runtime, std::move(program), memoryBytes, output, error)) {
      return false;
    }
  }
  if (compiledProgram && !startProgram(runtime, std::move(*compiledProgram), memoryBytes, output, error)) {
    return false;
  }
  return true;
}


}




