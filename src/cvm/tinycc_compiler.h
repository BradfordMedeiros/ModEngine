#ifndef MODENGINE_TINYCC_COMPILER_H
#define MODENGINE_TINYCC_COMPILER_H

#include <optional>
#include <string>
#include "./riscv_vm.h"

namespace modengine::cvm::tinycc {

std::optional<std::string> compile(const std::string& source, std::string& error);
std::optional<std::string> compileSourceFile(const std::string& path, std::string& error);
bool compileFile(const std::string& path, const std::string& output, std::string& error);

} // namespace modengine::cvm::tinycc

#endif
