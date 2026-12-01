#ifndef MODENGINE_SCRIPT_C_PROGRAM_H
#define MODENGINE_SCRIPT_C_PROGRAM_H

#include "host_binding.h"
#include "script_runtime.h"

#include <istream>
#include <limits>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace modengine::cvm {

constexpr std::int32_t printIntegerLine = 1;
constexpr std::int32_t printCharacter = 2;
constexpr std::int32_t printInteger = 3;
constexpr std::int32_t flushOutput = 4;

} // namespace modengine::cvm


namespace modengine::scripting {

inline std::optional<std::vector<Instruction>> loadCProgram(
    std::istream& input, std::string& error) {
  std::string line;
  if (!std::getline(input, line) || line != "MODVM1") {
    error = "invalid VM program header";
    return std::nullopt;
  }
  std::vector<Instruction> program;
  std::size_t lineNumber = 1;
  while (std::getline(input, line)) {
    ++lineNumber;
    std::istringstream row(line);
    std::string name, extra;
    std::int64_t operand;
    if (!(row >> name >> operand) || (row >> extra) ||
        operand < std::numeric_limits<std::int32_t>::min() ||
        operand > std::numeric_limits<std::int32_t>::max()) {
      error = "invalid instruction at line " + std::to_string(lineNumber);
      return std::nullopt;
    }
    Opcode opcode;
    bool hasOperand = false;
    if (name == "push") { opcode = Opcode::PushI32; hasOperand = true; }
    else if (name == "load") { opcode = Opcode::LoadLocal; hasOperand = true; }
    else if (name == "store") { opcode = Opcode::StoreLocal; hasOperand = true; }
    else if (name == "add") { opcode = Opcode::AddI32; }
    else if (name == "sub") { opcode = Opcode::SubI32; }
    else if (name == "mul") { opcode = Opcode::MulI32; }
    else if (name == "div") { opcode = Opcode::DivI32; }
    else if (name == "lt") { opcode = Opcode::LessI32; }
    else if (name == "eq") { opcode = Opcode::EqualI32; }
    else if (name == "load32") { opcode = Opcode::LoadMemoryI32; }
    else if (name == "store32") { opcode = Opcode::StoreMemoryI32; }
    else if (name == "jump") { opcode = Opcode::Jump; hasOperand = true; }
    else if (name == "jz") { opcode = Opcode::JumpIfZero; hasOperand = true; }
    else if (name == "host") { opcode = Opcode::CallHost; hasOperand = true; }
    else if (name == "halt") { opcode = Opcode::Halt; }
    else {
      error = "unknown instruction at line " + std::to_string(lineNumber);
      return std::nullopt;
    }
    if ((!hasOperand && operand != 0) ||
        ((opcode == Opcode::LoadLocal || opcode == Opcode::StoreLocal ||
          opcode == Opcode::CallHost) && operand < 0) ||
        (opcode == Opcode::CallHost &&
         (operand < cvm::printIntegerLine || operand > cvm::flushOutput))) {
      error = "invalid operand at line " + std::to_string(lineNumber);
      return std::nullopt;
    }
    program.push_back({opcode, static_cast<std::int32_t>(operand)});
    if (program.size() > 100000) {
      error = "VM program exceeds instruction limit";
      return std::nullopt;
    }
  }
  if (input.bad() || program.empty()) {
    error = "empty or unreadable VM program";
    return std::nullopt;
  }
  for (std::size_t i = 0; i < program.size(); ++i) {
    if (program[i].opcode == Opcode::Jump || program[i].opcode == Opcode::JumpIfZero) {
      const auto target = static_cast<std::int64_t>(i) + 1 + program[i].operand;
      if (target < 0 || static_cast<std::size_t>(target) >= program.size()) {
        error = "jump target outside VM program";
        return std::nullopt;
      }
    }
  }
  error.clear();
  return program;
}

inline ScriptId startCProgram(ScriptRuntime& runtime, std::vector<Instruction> program,
                              std::ostream& output) {
  const ScriptId id = runtime.create(std::move(program));
  bindHostFunction<void, std::int32_t>(*runtime.get(id), cvm::printIntegerLine,
      [&output](std::int32_t value) { output << value << std::endl; });
  bindHostFunction<void, std::int32_t>(*runtime.get(id), cvm::printCharacter,
      [&output](std::int32_t value) {
        output.put(static_cast<char>(static_cast<unsigned char>(value)));
      });
  bindHostFunction<void, std::int32_t>(*runtime.get(id), cvm::printInteger,
      [&output](std::int32_t value) { output << std::to_string(value); });
  bindHostFunction<void>(*runtime.get(id), cvm::flushOutput,
      [&output]() { output.flush(); });
  return id;
}

} // namespace modengine::scripting

#endif
