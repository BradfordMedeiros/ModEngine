#include "tinycc_compiler.h"

#include <libtcc.h>
#include <unistd.h>

#include "../package.h"
#include "../resources.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <system_error>
#include <utility>
#include <vector>

extern AdditionalVmSysCalls additionalVmSysCalls;

namespace modengine::cvm::tinycc {
namespace {

const char runtime[] = R"c(
typedef __SIZE_TYPE__ size_t;
typedef __builtin_va_list va_list;

void *memset(void *dst, int value, size_t count) {
  unsigned char *p = dst;
  while (count--) *p++ = value;
  return dst;
}
void *memcpy(void *dst, const void *src, size_t count) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  while (count--) *d++ = *s++;
  return dst;
}
void *memmove(void *dst, const void *src, size_t count) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  if (d < s) {
    while (count--) *d++ = *s++;
  } else {
    while (count--) d[count] = s[count];
  }
  return dst;
}
static void put_character(int c) {
  __asm__ volatile ("mv a0, %0\nli a7, 400\necall" : : "r" (c) : "a0", "a7");
}
static void flush_output(void) {
  __asm__ volatile ("li a7, 402\necall" : : : "a7");
}
static void invalid_format(void) {
  __asm__ volatile ("li a7, 403\necall" : : : "a7");
}
static void put_integer(int value) {
  unsigned int magnitude = (unsigned int)value;
  if (value < 0) {
    put_character('-');
    magnitude = 0u - magnitude;
  }
  char digits[10];
  int n = 0;
  do { digits[n++] = '0' + magnitude % 10; magnitude /= 10; } while (magnitude);
  while (n) put_character(digits[--n]);
}
static void put_unsigned_long_long(unsigned long long value) {
  char digits[20];
  int n = 0;
  do { digits[n++] = '0' + value % 10; value /= 10; } while (value);
  while (n) put_character(digits[--n]);
}
static void put_float(double value) {
  if (value != value) {
    put_character('n');
    put_character('a');
    put_character('n');
    return;
  }
  if (value < 0.0) {
    put_character('-');
    value = -value;
  }
  if (value >= 18446744073709551616.0) {
    put_character('o');
    put_character('v');
    put_character('e');
    put_character('r');
    put_character('f');
    put_character('l');
    put_character('o');
    put_character('w');
    return;
  }

  unsigned long long whole = (unsigned long long)value;
  unsigned int fraction = (unsigned int)((value - (double)whole) * 1000000.0 + 0.5);
  if (fraction == 1000000) {
    ++whole;
    fraction = 0;
  }
  put_unsigned_long_long(whole);
  put_character('.');
  unsigned int divisor = 100000;
  while (divisor) {
    put_character('0' + fraction / divisor % 10);
    divisor /= 10;
  }
}
void modprint(const char *format, ...) {
  va_list args;
  __builtin_va_start(args, format);
  while (*format) {
    if (*format != '%') {
      put_character(*format++);
      continue;
    }
    ++format;
    if (!*format) {
      invalid_format();
      break;
    }
    if (*format == '%') {
      put_character('%');
    } else if (*format == 'd' || *format == 'i') {
      put_integer(__builtin_va_arg(args, int));
    } else if (*format == 'f') {
      put_float(__builtin_va_arg(args, double));
    } else if (*format == 'c') {
      put_character(__builtin_va_arg(args, int));
    } else if (*format == 's') {
      const char *s = __builtin_va_arg(args, const char *);
      while (*s) put_character(*s++);
    } else {
      invalid_format();
    }
    ++format;
  }
  __builtin_va_end(args);
  flush_output();
}
int main(void);
void _start(void) {
  int result = main();
  __asm__ volatile ("mv a0, %0\nli a7, 93\necall" : : "r" (result) : "a0", "a7");
}
)c";

void onError(void* opaque, const char* message) {
  auto& error = *static_cast<std::string*>(opaque);
  if (!error.empty()) {
    error += '\n';
  }
  error += message;
}

struct TemporaryDirectory {
  std::string path;
  ~TemporaryDirectory() {
    if (path.empty()) {
      return;
    }
    std::error_code error;
    std::filesystem::remove_all(path, error);
    if (error) {
      std::fprintf(stderr, "could not clean up temporary directory %s: %s\n", path.c_str(), error.message().c_str());
    }
  }
};

struct GuestHeader {
  std::string fileName;
  std::string contents;
};


std::optional<std::string> compileInput(const std::string& input, bool file, std::string& error){
  static std::mutex compilerMutex;
  std::lock_guard<std::mutex> lock(compilerMutex);
  error.clear();
  std::error_code tempPathError;
  const auto tempPath = std::filesystem::temp_directory_path(tempPathError);
  if (tempPathError) {
    error = "could not locate temporary directory: " + tempPathError.message();
    return std::nullopt;
  }
  std::string name = (tempPath / "modengine-tcc-XXXXXX").string();
  if (!mkdtemp(name.data())) {
    error = std::string("could not create temporary directory in ") + tempPath.string() + ": " + std::strerror(errno);
    return std::nullopt;
  }
  TemporaryDirectory directory{std::move(name)};
  const std::string guestApiHeaderPath = resources::CVM_GUEST_API_HEADER;
  const auto guestApiHeader = readFileOrPackage(guestApiHeaderPath);
  const auto guestApiHeaderName = std::filesystem::path(guestApiHeaderPath).filename().string();
  if (guestApiHeader.empty() || guestApiHeaderName.empty()) {
    error = "could not load guest C API header: " + guestApiHeaderPath;
    return std::nullopt;
  }

  std::vector<GuestHeader> headers = {
    GuestHeader { .fileName = guestApiHeaderName, .contents = guestApiHeader },
  };
  const std::string guestUtilHeaderPath = resources::CVM_GUEST_UTIL_HEADER;
  const auto guestUtilHeader = readFileOrPackage(guestUtilHeaderPath);
  const auto guestUtilHeaderName = std::filesystem::path(guestUtilHeaderPath).filename().string();
  if (guestUtilHeader.empty() || guestUtilHeaderName.empty()) {
    error = "could not load guest C API utility header: " + guestUtilHeaderPath;
    return std::nullopt;
  }
  headers.push_back(
      GuestHeader { .fileName = guestUtilHeaderName, .contents = guestUtilHeader });
  if (!additionalVmSysCalls.header.empty()) {
    static auto headerName =  std::filesystem::path(additionalVmSysCalls.header).filename().string();
    static auto headerContents = readFileOrPackage(additionalVmSysCalls.header);
    headers.push_back(GuestHeader { .fileName = headerName, .contents = headerContents });
  }

  for (const auto& header : headers) {
    std::ofstream output(directory.path + "/" + header.fileName, std::ios::binary);
    output << header.contents;
    if (!output) {
      error = "could not write C API header " + header.fileName;
      return std::nullopt;
    }
  }
  std::unique_ptr<TCCState, decltype(&tcc_delete)> state(tcc_new(), tcc_delete);
  if (!state) {
    error = "could not initialize TinyCC";
    return std::nullopt;
  }
  tcc_set_error_func(state.get(), &error, onError);
  int compileStatus = tcc_set_options(state.get(), "-static -nostdlib -nostdinc -Wl,-e,_start");
  if (compileStatus >= 0) {
    compileStatus = tcc_set_output_type(state.get(), TCC_OUTPUT_EXE);
  }
  if (compileStatus >= 0) {
    compileStatus = tcc_add_include_path(state.get(), directory.path.c_str());
  }
  if (compileStatus >= 0) {
    compileStatus = tcc_compile_string(state.get(), runtime);
  }
  if (compileStatus >= 0) {
    if (file) {
      compileStatus = tcc_add_file(state.get(), input.c_str());
    } else {
      compileStatus = tcc_compile_string(state.get(), input.c_str());
    }
  }
  if (compileStatus < 0) {
    if (error.empty()) {
      error = "TinyCC compilation failed";
    }
    return std::nullopt;
  }

  const std::string path = directory.path + "/program";
  const int result = tcc_output_file(state.get(), path.c_str());
  std::ifstream compiled(path, std::ios::binary | std::ios::ate);
  const auto length = compiled.tellg();
  std::string bytes;
  bool readOk = result == 0 && length > 0 && length <= 16 * 1024 * 1024;
  if (readOk) {
    bytes.resize(static_cast<std::size_t>(length));
    compiled.seekg(0);
    readOk = static_cast<bool>(compiled.read(bytes.data(), length));
  }
  compiled.close();
  if (result != 0 || !readOk) {
    if (error.empty()) {
      error = "could not link TinyCC program";
    }
    return std::nullopt;
  }
  error.clear();
  return bytes;
}

} // namespace

// Compiles provided source and returns the program into a string 
std::optional<std::string> compile(const std::string& source, std::string& error) {
  return compileInput(source, false, error);
}

// Compiles file and returns the compiled program into a string
std::optional<std::string> compileSourceFile(const std::string& path, std::string& error) {
  return compileInput(path, true, error);
}

// Compiles file at path and writes the binary to output
bool compileFile(const std::string& path, const std::string& output, std::string& error) {
  const auto program = compileInput(path, true, error);
  if (!program) {
    return false;
  }
  std::ofstream file(output, std::ios::binary | std::ios::trunc);
  file.write(program->data(), static_cast<std::streamsize>(program->size()));
  if (!file) {
    error = "could not write compiled program";
    return false;
  }
  return true;
}

} // namespace modengine::cvm::tinycc
