#include "compiler.h"
#include "abi.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace modengine::cvm {
namespace {

struct Token {
  std::string text;
  std::size_t line;
  std::size_t column;
};

bool letter(char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

bool digit(char ch) {
  return ch >= '0' && ch <= '9';
}

std::vector<Token> tokenize(const std::string& source) {
  if (source.find("\\\n") != std::string::npos ||
      source.find("\\\r\n") != std::string::npos) {
    throw std::runtime_error("line continuations are not supported");
  }
  std::vector<Token> tokens;
  std::size_t pos = 0, line = 1, column = 1;
  auto advance = [&]() {
    if (source[pos++] == '\n') {
      ++line;
      column = 1;
    } else {
      ++column;
    }
  };
  while (pos < source.size()) {
    const char ch = source[pos];
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' ||
        ch == '\f' || ch == '\v') {
      advance();
      continue;
    }
    if (ch == '/' && pos + 1 < source.size() && source[pos + 1] == '/') {
      while (pos < source.size() && source[pos] != '\n') advance();
      continue;
    }
    if (ch == '/' && pos + 1 < source.size() && source[pos + 1] == '*') {
      advance();
      advance();
      while (pos + 1 < source.size() && !(source[pos] == '*' && source[pos + 1] == '/')) {
        advance();
      }
      if (pos + 1 >= source.size()) throw std::runtime_error("unterminated comment");
      advance();
      advance();
      continue;
    }
    const auto start = pos, startLine = line, startColumn = column;
    if (ch == '"') {
      advance();
      while (pos < source.size() && source[pos] != '"') {
        if (source[pos] == '\n' || source[pos] == '\r' || source[pos] == '\0') {
          throw std::runtime_error("unterminated string literal");
        }
        if (source[pos] == '\\') {
          advance();
          if (pos == source.size()) throw std::runtime_error("unterminated string literal");
        }
        advance();
      }
      if (pos == source.size()) throw std::runtime_error("unterminated string literal");
      advance();
    } else if (letter(ch)) {
      while (pos < source.size() && (letter(source[pos]) || digit(source[pos]))) advance();
    } else if (digit(ch)) {
      while (pos < source.size() && digit(source[pos])) advance();
    } else if (ch == '.' && source.compare(pos, 3, "...") == 0) {
      advance();
      advance();
      advance();
    } else if (std::string("{}();,.=+-*/<!").find(ch) != std::string::npos) {
      advance();
      if ((ch == '=' || ch == '!') && pos < source.size() && source[pos] == '=') advance();
    } else {
      throw std::runtime_error(std::to_string(line) + ":" + std::to_string(column) +
                               ": unexpected character");
    }
    tokens.push_back({source.substr(start, pos - start), startLine, startColumn});
  }
  tokens.push_back({"<eof>", line, column});
  return tokens;
}

struct Instruction {
  std::string opcode;
  std::int32_t operand;
};

struct Member {
  std::string name;
  std::string type;
  std::int32_t offset;
};

struct StructType {
  std::vector<Member> members;
  std::int32_t size = 0;
};

struct Variable {
  std::int32_t location;
  std::string type;
  bool memory;
};

class Compiler {
public:
  explicit Compiler(const std::string& source) : tokens_(tokenize(source)) {}

  std::string run() {
    while (current().text == "extern" || current().text == "struct") {
      if (accept("struct")) {
        structDefinition();
        continue;
      }
      expect("extern");
      expect("void");
      if (accept("engine_print_i32")) {
        expect("(");
        expect("int");
        if (current().text != ")") name();
        expect(")");
        expect(";");
        if (printDeclared_) error("duplicate engine_print_i32 declaration");
        printDeclared_ = true;
      } else {
        expect("modprint");
        expect("(");
        expect("const");
        expect("char");
        expect("*");
        if (current().text != ",") name();
        expect(",");
        expect("...");
        expect(")");
        expect(";");
        if (modprintDeclared_) error("duplicate modprint declaration");
        modprintDeclared_ = true;
      }
    }
    expect("int");
    expect("main");
    expect("(");
    expect("void");
    expect(")");
    block();
    emit("push", 0);
    emit("halt");
    expect("<eof>");
    std::ostringstream result;
    result << "MODVM1\n";
    for (const auto& instruction : code_) {
      result << instruction.opcode << ' ' << instruction.operand << '\n';
    }
    return result.str();
  }

private:
  const Token& current() const { return tokens_.at(index_); }

  [[noreturn]] void error(const std::string& message) const {
    throw std::runtime_error(std::to_string(current().line) + ":" +
                             std::to_string(current().column) + ": " + message);
  }

  bool accept(const std::string& value) {
    if (current().text != value) return false;
    ++index_;
    return true;
  }

  void expect(const std::string& value) {
    if (!accept(value)) error("expected '" + value + "', got '" + current().text + "'");
  }

  std::string name() {
    static const std::unordered_set<std::string> keywords = {
      "auto", "break", "case", "char", "const", "continue", "default", "do", "double",
      "else", "enum", "extern", "float", "for", "goto", "if", "inline", "int", "long",
      "register", "restrict", "return", "short", "signed", "sizeof", "static", "struct",
      "switch", "typedef", "union", "unsigned", "void", "volatile", "while", "_Alignas",
      "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic", "_Imaginary", "_Noreturn",
      "_Static_assert", "_Thread_local",
    };
    const auto value = current().text;
    if (value.empty() || !letter(value[0]) || keywords.count(value)) {
      error("expected an identifier");
    }
    ++index_;
    return value;
  }

  std::size_t emit(const std::string& opcode, std::int32_t operand = 0) {
    if (code_.size() >= 100000) error("program exceeds instruction limit");
    code_.push_back({opcode, operand});
    return code_.size() - 1;
  }

  void patch(std::size_t index, std::size_t target) {
    code_[index].operand = static_cast<std::int32_t>(target) - static_cast<std::int32_t>(index) - 1;
  }

  Variable lookup(const std::string& value) {
    if (initializing_ && *initializing_ == value) {
      error("a variable cannot be read in its own initializer");
    }
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
      const auto found = scope->find(value);
      if (found != scope->end()) return found->second;
    }
    error("unknown variable '" + value + "'");
  }

  const StructType& structType(const std::string& value) const {
    const auto found = structs_.find(value);
    if (found == structs_.end()) error("unknown struct '" + value + "'");
    return found->second;
  }

  void structDefinition() {
    const auto tag = name();
    if (structs_.count(tag)) error("duplicate struct '" + tag + "'");
    expect("{");
    StructType definition;
    std::unordered_set<std::string> names;
    while (current().text != "}") {
      std::string type;
      if (accept("struct")) {
        type = name();
        structType(type);
      } else {
        expect("int");
      }
      const auto member = name();
      if (!names.insert(member).second) error("duplicate struct member '" + member + "'");
      expect(";");
      const auto size = type.empty() ? 4 : structType(type).size;
      if (size > 65532 - definition.size) error("struct is too large");
      definition.members.push_back({member, type, definition.size});
      definition.size += size;
    }
    if (definition.members.empty()) error("empty structs are not supported");
    expect("}");
    expect(";");
    structs_.emplace(tag, std::move(definition));
  }

  Variable memberAccess(const std::string& value) {
    auto variable = lookup(value);
    while (accept(".")) {
      if (variable.type.empty()) error("member access requires a struct");
      const auto member = name();
      const auto& definition = structType(variable.type);
      bool found = false;
      for (const auto& field : definition.members) {
        if (field.name == member) {
          variable.location += field.offset;
          variable.type = field.type;
          found = true;
          break;
        }
      }
      if (!found) error("unknown struct member '" + member + "'");
    }
    return variable;
  }

  void initializeStruct(const std::string& type, std::int32_t address) {
    const auto& definition = structType(type);
    expect("{");
    std::size_t index = 0;
    while (current().text != "}") {
      if (index >= definition.members.size()) error("too many struct initializers");
      const auto& member = definition.members[index++];
      if (member.type.empty()) {
        emit("push", address + member.offset);
        expression();
        emit("store32");
      } else {
        initializeStruct(member.type, address + member.offset);
      }
      if (!accept(",")) break;
    }
    if (index == 0) error("empty struct initializer is not supported");
    expect("}");
  }

  void block() {
    expect("{");
    scopes_.emplace_back();
    while (current().text != "}") {
      if (current().text == "<eof>") error("unterminated block");
      statement();
    }
    expect("}");
    scopes_.pop_back();
  }

  void statement() {
    if (current().text == "{") {
      block();
    } else if (accept("int")) {
      const auto variable = name();
      if (variable == "engine_print_i32" || variable == "modprint") {
        error("cannot shadow the host function");
      }
      if (scopes_.back().count(variable)) error("duplicate variable '" + variable + "'");
      if (nextLocal_ >= 1024) error("too many local variables");
      const auto slot = nextLocal_++;
      if (accept("=")) {
        const auto previous = initializing_;
        initializing_ = variable;
        expression();
        initializing_ = previous;
      } else {
        emit("push", 0);
      }
      expect(";");
      emit("store", slot);
      scopes_.back()[variable] = {slot, "", false};
    } else if (accept("struct")) {
      const auto type = name();
      const auto& definition = structType(type);
      const auto variable = name();
      if (variable == "engine_print_i32" || variable == "modprint") {
        error("cannot shadow the host function");
      }
      if (scopes_.back().count(variable)) error("duplicate variable '" + variable + "'");
      if (definition.size > 65536 - nextAddress_) error("struct storage exceeds VM memory");
      const auto address = nextAddress_;
      nextAddress_ += definition.size;
      if (accept("=")) {
        const auto previous = initializing_;
        initializing_ = variable;
        for (std::int32_t offset = 0; offset < definition.size; offset += 4) {
          emit("push", address + offset);
          emit("push", 0);
          emit("store32");
        }
        initializeStruct(type, address);
        initializing_ = previous;
      }
      expect(";");
      scopes_.back()[variable] = {address, type, true};
    } else if (accept("while")) {
      const auto start = code_.size();
      expect("(");
      expression();
      expect(")");
      const auto exit = emit("jz");
      block();
      const auto back = emit("jump");
      patch(back, start);
      patch(exit, code_.size());
    } else if (accept("for")) {
      expect("(");
      expect(";");
      expect(";");
      expect(")");
      const auto start = code_.size();
      block();
      const auto back = emit("jump");
      patch(back, start);
    } else if (accept("if")) {
      expect("(");
      expression();
      expect(")");
      const auto alternative = emit("jz");
      block();
      if (accept("else")) {
        const auto end = emit("jump");
        patch(alternative, code_.size());
        block();
        patch(end, code_.size());
      } else {
        patch(alternative, code_.size());
      }
    } else if (accept("return")) {
      expression();
      expect(";");
      emit("halt");
    } else if (accept("engine_print_i32")) {
      if (!printDeclared_) error("engine_print_i32 must be declared with extern");
      expect("(");
      expression();
      expect(")");
      expect(";");
      emit("host", printIntegerLine);
    } else if (accept("modprint")) {
      modprintStatement();
    } else {
      const auto variable = name();
      const auto destination = memberAccess(variable);
      expect("=");
      if (destination.type.empty()) {
        if (destination.memory) emit("push", destination.location);
        expression();
        expect(";");
        emit(destination.memory ? "store32" : "store", destination.memory ? 0 : destination.location);
      } else {
        const auto source = memberAccess(name());
        if (source.type != destination.type) error("incompatible struct assignment");
        expect(";");
        const auto size = structType(destination.type).size;
        for (std::int32_t offset = 0; offset < size; offset += 4) {
          emit("push", destination.location + offset);
          emit("push", source.location + offset);
          emit("load32");
          emit("store32");
        }
      }
    }
  }

  std::string stringLiteral() {
    const auto text = current().text;
    if (text.empty() || text[0] != '"') error("modprint requires a string literal");
    ++index_;
    std::string value;
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
      if (text[i] != '\\') {
        value.push_back(text[i]);
        continue;
      }
      const char escape = text[++i];
      switch (escape) {
      case 'a': value.push_back('\a'); break;
      case 'b': value.push_back('\b'); break;
      case 'f': value.push_back('\f'); break;
      case 'n': value.push_back('\n'); break;
      case 'r': value.push_back('\r'); break;
      case 't': value.push_back('\t'); break;
      case 'v': value.push_back('\v'); break;
      case '\\': value.push_back('\\'); break;
      case '"': value.push_back('"'); break;
      case '?': value.push_back('?'); break;
      default: error("unsupported string escape");
      }
    }
    return value;
  }

  void modprintStatement() {
    if (!modprintDeclared_) error("modprint requires an extern declaration");
    expect("(");
    const auto format = stringLiteral();
    struct Part {
      char value;
      bool argument;
    };
    std::vector<Part> parts;
    std::vector<char> argumentTypes;
    for (std::size_t i = 0; i < format.size(); ++i) {
      if (format[i] != '%') {
        parts.push_back({format[i], false});
        continue;
      }
      if (++i == format.size()) error("incomplete modprint format");
      if (format[i] == '%') parts.push_back({'%', false});
      else if (format[i] == 'd' || format[i] == 'i' || format[i] == 'c' || format[i] == 's') {
        parts.push_back({format[i], true});
        argumentTypes.push_back(format[i]);
      } else error("unsupported modprint format specifier");
    }
    struct Argument {
      std::int32_t slot;
      std::string text;
    };
    std::vector<Argument> arguments;
    for (const char type : argumentTypes) {
      expect(",");
      if (type == 's') {
        arguments.push_back({0, stringLiteral()});
      } else {
        if (nextLocal_ >= 1024) error("too many local variables");
        expression();
        const auto slot = nextLocal_++;
        emit("store", slot);
        arguments.push_back({slot, {}});
      }
    }
    expect(")");
    expect(";");
    std::size_t argument = 0;
    for (const auto& part : parts) {
      if (part.argument) {
        const auto& value = arguments[argument++];
        if (part.value == 's') {
          for (const char ch : value.text) {
            emit("push", static_cast<unsigned char>(ch));
            emit("host", printCharacter);
          }
        } else {
          emit("load", value.slot);
          emit("host", part.value == 'c' ? printCharacter : printInteger);
        }
      } else {
        emit("push", static_cast<unsigned char>(part.value));
        emit("host", printCharacter);
      }
    }
    emit("host", flushOutput);
  }

  void expression(int minimum = 0) {
    if (accept("!")) {
      expression(5);
      emit("push", 0);
      emit("eq");
    } else if (accept("-")) {
      if (accept("2147483648")) {
        emit("push", std::numeric_limits<std::int32_t>::min());
      } else {
        emit("push", 0);
        expression(5);
        emit("sub");
      }
    } else if (accept("(")) {
      expression();
      expect(")");
    } else if (!current().text.empty() && digit(current().text[0])) {
      const auto value = current().text;
      if ((value.size() > 1 && value[0] == '0') || value.size() > 10) {
        error("only int32 decimal literals are supported");
      }
      const auto number = std::stoll(value);
      if (number > std::numeric_limits<std::int32_t>::max()) {
        error("integer literal does not fit in int32");
      }
      ++index_;
      emit("push", static_cast<std::int32_t>(number));
    } else {
      const auto variable = name();
      const auto value = memberAccess(variable);
      if (!value.type.empty()) error("struct values are not supported in expressions");
      if (value.memory) {
        emit("push", value.location);
        emit("load32");
      } else {
        emit("load", value.location);
      }
    }

    while (true) {
      const auto op = current().text;
      int precedence = 0;
      if (op == "==" || op == "!=") precedence = 1;
      else if (op == "<") precedence = 2;
      else if (op == "+" || op == "-") precedence = 3;
      else if (op == "*" || op == "/") precedence = 4;
      else break;
      if (precedence < minimum) break;
      ++index_;
      expression(precedence + 1);
      if (op == "!=") {
        emit("eq");
        emit("push", 0);
        emit("eq");
      } else if (op == "==") emit("eq");
      else if (op == "<") emit("lt");
      else if (op == "+") emit("add");
      else if (op == "-") emit("sub");
      else if (op == "*") emit("mul");
      else emit("div");
    }
  }

  std::vector<Token> tokens_;
  std::size_t index_ = 0;
  std::vector<Instruction> code_;
  std::vector<std::unordered_map<std::string, Variable>> scopes_;
  std::unordered_map<std::string, StructType> structs_;
  std::int32_t nextLocal_ = 0;
  std::int32_t nextAddress_ = 4;
  bool printDeclared_ = false;
  bool modprintDeclared_ = false;
  std::optional<std::string> initializing_;
};

} // namespace

std::optional<std::string> compile(const std::string& source, std::string& error) {
  try {
    auto result = Compiler(source).run();
    error.clear();
    return result;
  } catch (const std::exception& exception) {
    error = exception.what();
    return std::nullopt;
  }
}

std::optional<std::string> compileSourceFile(const std::string& inputPath, std::string& error) {
  std::ifstream input(inputPath, std::ios::binary);
  if (!input) {
    error = "could not open source file";
    return std::nullopt;
  }
  std::ostringstream source;
  source << input.rdbuf();
  if (input.bad()) {
    error = "could not read source file";
    return std::nullopt;
  }
  return compile(source.str(), error);
}

bool compileFile(const std::string& inputPath, const std::string& outputPath, std::string& error) {
  std::error_code inputError, outputError;
  const auto inputResolved = std::filesystem::weakly_canonical(inputPath, inputError);
  const auto outputResolved = std::filesystem::weakly_canonical(outputPath, outputError);
  std::error_code equivalentError;
  const bool sameFile = std::filesystem::equivalent(inputPath, outputPath, equivalentError);
  if (inputError || outputError || inputResolved == outputResolved || sameFile) {
    error = "invalid output path or output would overwrite the source";
    return false;
  }
  auto program = compileSourceFile(inputPath, error);
  if (!program) return false;
  std::ofstream output(outputPath, std::ios::binary);
  if (!output || !(output << *program) || !output.flush()) {
    error = "could not write VM program";
    return false;
  }
  return true;
}

} // namespace modengine::cvm
