#include "./benchmark.h"
#include "../riscv_vm.h"
#include "../tinycc_compiler.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

int vm_benchmark_workload(unsigned int iterations);
int vm_benchmark_branches(unsigned int iterations);
int vm_benchmark_memory(unsigned int iterations);
int vm_benchmark_floating(unsigned int iterations);

namespace {

struct Options {
  std::string workload = "all";
  bool json = false;
  unsigned int iterations = 100000;
  unsigned int samples = 5;
  std::uint64_t fuel = 100000;
};

std::uint64_t parseNumber(const char* text, std::uint64_t maximum) {
  std::string input(text);
  if (input.empty() || input.find_first_not_of("0123456789") != std::string::npos) {
    throw std::invalid_argument("expected a positive integer");
  }
  auto value = std::stoull(input);
  if (!value || value > maximum) {
    throw std::invalid_argument("value out of range");
  }
  return value;
}

Options parseOptions(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--test-cvm") {
      continue;
    }
    if (arg == "--help") {
      std::cout << "Usage: modengine --test-cvm [--workload all|mixed|branches|memory|floating] "
                   "[--iterations N] [--samples N] [--fuel N] [--json]\n"
                   "Defaults: all workloads, 100000 iterations, 5 samples, "
                   "100000 instructions per VM run.\n";
      std::exit(0);
    }
    if (arg == "--json") {
      options.json = true;
      continue;
    }
    if (i + 1 == argc) {
      throw std::invalid_argument("missing value for " + arg);
    }
    if (arg == "--workload") {
      options.workload = argv[++i];
    } else if (arg == "--iterations") {
      options.iterations = parseNumber(argv[++i], 10000000);
    } else if (arg == "--samples") {
      options.samples = parseNumber(argv[++i], 100);
    } else if (arg == "--fuel") {
      options.fuel = parseNumber(argv[++i], 1000000000);
    } else {
      throw std::invalid_argument("unknown option: " + arg);
    }
  }
  return options;
}

double medianMilliseconds(std::vector<std::chrono::nanoseconds> samples) {
  std::sort(samples.begin(), samples.end());
  const auto middle = samples.size() / 2;
  double nanoseconds = static_cast<double>(samples[middle].count());
  if (samples.size() % 2 == 0) {
    nanoseconds = (nanoseconds + samples[middle - 1].count()) / 2.0;
  }
  return nanoseconds / 1000000.0;
}

struct VmRun {
  std::chrono::nanoseconds startup;
  std::chrono::nanoseconds execution;
  std::uint64_t instructions;
  std::uint64_t chunks;
};

struct Workload {
  const char* name;
  const char* file;
  const char* symbol;
  int (*native)(unsigned int);
};

const Workload workloads[] = {
  {"mixed", "workload.cpp", "vm_benchmark_workload", vm_benchmark_workload},
  {"branches", "branches.cpp", "vm_benchmark_branches", vm_benchmark_branches},
  {"memory", "memory.cpp", "vm_benchmark_memory", vm_benchmark_memory},
  {"floating", "floating.cpp", "vm_benchmark_floating", vm_benchmark_floating},
};

std::filesystem::path workloadPath(const char* file) {
  const auto sourcePath = std::filesystem::path(__FILE__).parent_path() / "benchmarks" / file;
  if (std::filesystem::exists(sourcePath)) {
    return sourcePath;
  }

  std::error_code error;
  const auto executable = std::filesystem::read_symlink("/proc/self/exe", error);
  for (auto directory : {std::filesystem::current_path(),
                         error ? std::filesystem::path{} : executable.parent_path()}) {
    while (!directory.empty()) {
      const auto candidate = directory / "src" / "cvm" / "benchmarks" / file;
      if (std::filesystem::exists(candidate)) {
        return candidate;
      }
      const auto parent = directory.parent_path();
      if (parent == directory) {
        break;
      }
      directory = parent;
    }
  }
  return sourcePath;
}

std::string jsonString(const std::string& value) {
  const char* hex = "0123456789abcdef";
  std::string result = "\"";
  for (unsigned char ch : value) {
    if (ch == '"' || ch == '\\') {
      result += '\\';
      result += static_cast<char>(ch);
    } else if (ch < 32) {
      result += "\\u00";
      result += hex[ch >> 4];
      result += hex[ch & 15];
    } else {
      result += static_cast<char>(ch);
    }
  }
  return result + '"';
}

VmRun runVm(const std::string& binary, const Options& options, int expected) {
  std::ostringstream output;
  const auto start = std::chrono::steady_clock::now();
  modengine::cvm::RiscvVm vm;
  modengine::cvm::init(vm, binary, output);
  const auto initialized = std::chrono::steady_clock::now();
  const std::uint64_t maxInstructions = 1000000ull + 1000ull * options.iterations;
  std::uint64_t chunks = 0;
  while (!vm.isHalted && !vm.error) {
    const auto remaining = maxInstructions - vm.instructions;
    if (!remaining) {
      throw std::runtime_error("VM exceeded the benchmark instruction limit");
    }
    const auto result = modengine::cvm::run(vm, std::min(options.fuel, remaining));
    ++chunks;
    if (result != modengine::scripting::RunResult::OutOfFuel &&
        result != modengine::scripting::RunResult::Halted &&
        result != modengine::scripting::RunResult::Faulted) {
      throw std::runtime_error("VM unexpectedly yielded or suspended");
    }
  }
  const auto finished = std::chrono::steady_clock::now();
  if (vm.error) {
    throw std::runtime_error("VM fault: " + *vm.error);
  }
  if (vm.stack.empty() || vm.stack.back() != expected) {
    throw std::runtime_error("native and VM checksums differ");
  }
  return {initialized - start, finished - initialized, vm.instructions, chunks};
}

void runBenchmark(const Workload& workload, const Options& options) {
  const std::string path = workloadPath(workload.file).string();
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("cannot open benchmark workload source: " + path);
  }
  const std::string text((std::istreambuf_iterator<char>(file)), {});
  if (file.bad()) {
    throw std::runtime_error("cannot read benchmark workload source");
  }
  const std::string source = text + "\nint main(void) { return " + workload.symbol + "(" +
                             std::to_string(options.iterations) + "u); }\n";
  std::string error;
  const auto compileStart = std::chrono::steady_clock::now();
  auto binary = modengine::cvm::tinycc::compile(source, error);
  const auto compileEnd = std::chrono::steady_clock::now();
  if (!binary) {
    throw std::runtime_error("TinyCC compilation failed: " + error);
  }

  volatile unsigned int nativeIterations = options.iterations;
  const int expected = workload.native(nativeIterations);
  runVm(*binary, options, expected);
  std::vector<std::chrono::nanoseconds> nativeTimes, vmTimes, startupTimes;
  std::uint64_t instructions = 0, chunks = 0;
  for (unsigned int i = 0; i < options.samples; ++i) {
    const auto nativeStart = std::chrono::steady_clock::now();
    const int nativeResult = workload.native(nativeIterations);
    const auto nativeEnd = std::chrono::steady_clock::now();
    if (nativeResult != expected) {
      throw std::runtime_error("native checksums differ");
    }
    nativeTimes.push_back(nativeEnd - nativeStart);
    const auto result = runVm(*binary, options, expected);
    vmTimes.push_back(result.execution);
    startupTimes.push_back(result.startup);
    if (i && (instructions != result.instructions || chunks != result.chunks)) {
      throw std::runtime_error("VM execution count changed between samples");
    }
    instructions = result.instructions;
    chunks = result.chunks;
  }
  const double nativeMs = medianMilliseconds(nativeTimes);
  const double vmMs = medianMilliseconds(vmTimes);
  const double compileMs = std::chrono::duration<double, std::milli>(compileEnd - compileStart).count();
  const double startupMs = medianMilliseconds(startupTimes);
  if (options.json) {
    std::cout << std::setprecision(17)
              << "{\"workload\":" << jsonString(workload.name)
              << ",\"iterations\":" << options.iterations
              << ",\"samples\":" << options.samples
              << ",\"fuel\":" << options.fuel
              << ",\"checksum\":" << expected
              << ",\"compile_ms\":" << compileMs
              << ",\"startup_ms\":" << startupMs
              << ",\"native_ms\":" << nativeMs
              << ",\"vm_ms\":" << vmMs
              << ",\"instructions\":" << instructions
              << ",\"run_calls\":" << chunks << '}';
    return;
  }
  std::cout << std::fixed << std::setprecision(6)
            << "Workload: " << workload.name << '\n'
            << "Iterations: " << options.iterations << ", samples: " << options.samples
            << ", fuel per run: " << options.fuel << '\n'
            << "Checksum: " << expected << '\n'
            << "TinyCC compilation: " << compileMs << " ms\n"
            << "VM startup median: " << startupMs << " ms\n"
            << "Native execution median: " << nativeMs << " ms\n"
            << "VM execution median: " << vmMs << " ms\n"
            << "VM instructions: " << instructions << ", run calls: " << chunks << '\n';
  if (nativeMs > 0) {
    std::cout << "VM/native execution ratio: " << std::setprecision(3) << vmMs / nativeMs << "x\n";
  } else {
    std::cout << "VM/native ratio unavailable: native timer resolution too low\n";
  }
}
}

int modengine::cvm::runBenchmark(int argc, char** argv) {
  try {
    static_assert(sizeof(unsigned int) == 4, "benchmark requires 32-bit unsigned integers");
    const Options options = parseOptions(argc, argv);
    bool found = false;
    if (options.json) {
      std::cout << '[';
    }
    for (const auto& workload : workloads) {
      if (options.workload == "all" || options.workload == workload.name) {
        if (found) {
          std::cout << (options.json ? "," : "\n");
        }
        found = true;
        runBenchmark(workload, options);
      }
    }
    if (!found) {
      throw std::invalid_argument("unknown workload: " + options.workload);
    }
    if (options.json) {
      std::cout << "]\n";
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "test-cvm: " << error.what() << '\n';
    return 1;
  }
}
