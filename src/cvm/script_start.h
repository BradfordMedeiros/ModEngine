#ifndef MODENGINE_CVM_SCRIPT_START_H
#define MODENGINE_CVM_SCRIPT_START_H

#include <iosfwd>
#include <optional>
#include <string>

struct CustomApiBindings;

namespace modengine::scripting {
struct ScriptRuntime;
}

namespace modengine::cvm {

bool startScripts(scripting::ScriptRuntime& runtime, CustomApiBindings& api,
                  const std::string& programPath, std::optional<std::string> compiledProgram,
                  int memoryBytes, std::ostream& output, std::string& error);

}

#endif
