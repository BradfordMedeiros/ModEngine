#ifndef MODENGINE_CVM_COMPILER_H
#define MODENGINE_CVM_COMPILER_H

#include <optional>
#include <string>

namespace modengine::cvm {

std::optional<std::string> compile(const std::string& source, std::string& error);
std::optional<std::string> compileSourceFile(const std::string& inputPath, std::string& error);
bool compileFile(const std::string& inputPath, const std::string& outputPath, std::string& error);

} // namespace modengine::cvm

#endif
