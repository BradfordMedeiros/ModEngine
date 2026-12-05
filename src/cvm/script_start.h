#ifndef MODENGINE_CVM_SCRIPT_START_H
#define MODENGINE_CVM_SCRIPT_START_H

#include <iosfwd>
#include <optional>
#include <string>
#include "./script_runtime.h"
#include "../cscript/cscript_binding.h"

struct CustomApiBindings;

namespace modengine::cvm {

bool startScripts(scripting::ScriptRuntime& runtime, 
    const std::string& programPath, std::optional<std::string> compiledProgram,
    int memoryBytes, std::ostream& output, std::string& error);


uint64_t startVm(std::string& binary);

}

#endif
