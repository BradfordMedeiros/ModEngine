#ifndef MODENGINE_CVM_COMPILE_AND_LOAD_H
#define MODENGINE_CVM_COMPILE_AND_LOAD_H

#include "compiler.h"
#include "../scripting/c_program.h"

#include <sstream>

namespace modengine::cvm {

inline std::optional<std::vector<scripting::Instruction>> compileAndLoad(
    const std::string& inputPath, std::string& error) {
  const auto program = compileSourceFile(inputPath, error);
  if (!program) return std::nullopt;
  std::istringstream input(*program);
  return scripting::loadCProgram(input, error);
}

} // namespace modengine::cvm

#endif
