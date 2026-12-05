#include "riscv_vm.h"

#include <libriscv/machine.hpp>

#include <algorithm>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <utility>

extern CustomApiBindings* mainApi;

namespace modengine::cvm {
namespace detail {

template <typename T> using Bare = std::remove_cv_t<std::remove_reference_t<T>>;
template <typename T> struct Optional : std::false_type {};
template <typename T> struct Optional<std::optional<T>> : std::true_type { using Value = T; };
template <typename T, typename = void> struct HasXY : std::false_type {};
template <typename T> struct HasXY<T, std::void_t<decltype(T{}.x), decltype(T{}.y)>> : std::true_type {};
template <typename T, typename = void> struct HasZ : std::false_type {};
template <typename T> struct HasZ<T, std::void_t<decltype(T{}.z)>> : std::true_type {};
template <typename T, typename = void> struct HasW : std::false_type {};
template <typename T> struct HasW<T, std::void_t<decltype(T{}.w)>> : std::true_type {};
template <typename T, typename = void> struct HasHint : std::false_type {};
template <typename T> struct HasHint<T, std::void_t<decltype(T{}.hint)>> : std::true_type {};
template <typename T> struct FunctionArguments;
template <typename R, typename... Args>
struct FunctionArguments<R (*)(Args...)> { using Types = std::tuple<Args...>; };

enum AttributeType : std::uint32_t {
  ATTR_STRING = 1,
  ATTR_FLOAT = 2,
  ATTR_BOOL = 3,
  ATTR_VEC2 = 4,
  ATTR_VEC3 = 5,
  ATTR_VEC4 = 6,
};

template <typename T>
using Storage = std::conditional_t<std::is_same_v<Bare<T>, const char*> || HasHint<Bare<T>>::value, std::optional<std::string>, Bare<T>>;

inline std::size_t guestAddress(std::uint64_t address) {
  if (!address || address > std::numeric_limits<std::size_t>::max()) {
    throw std::runtime_error("invalid engine API pointer");
  }
  return static_cast<std::size_t>(address);
}

inline std::uint32_t read32(RiscvVm& vm, std::uint64_t address) {
  std::uint8_t bytes[4];
  if (!readMemory(vm, guestAddress(address), bytes, sizeof(bytes))) {
    throw std::runtime_error("invalid engine API pointer");
  }
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < sizeof(bytes); ++i) value |= std::uint32_t(bytes[i]) << (8 * i);
  return value;
}

inline std::uint64_t read64(RiscvVm& vm, std::uint64_t address) {
  std::uint8_t bytes[8];
  if (!readMemory(vm, guestAddress(address), bytes, sizeof(bytes))) {
    throw std::runtime_error("invalid engine API pointer");
  }
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < sizeof(bytes); ++i) value |= std::uint64_t(bytes[i]) << (8 * i);
  return value;
}

inline std::string readString(RiscvVm& vm, std::uint64_t address) {
  guestAddress(address);
  std::string result;
  for (std::size_t i = 0; i < 4096; ++i) {
    if (address > std::numeric_limits<std::size_t>::max() - i) {
      throw std::runtime_error("invalid engine API string");
    }
    std::uint8_t byte;
    if (!readMemory(vm, static_cast<std::size_t>(address) + i, &byte, 1)) {
      throw std::runtime_error("invalid engine API string");
    }
    if (!byte) {
      return result;
    }
    result.push_back(static_cast<char>(byte));
  }
  throw std::runtime_error("engine API string exceeds 4095 bytes");
}

inline float fromFloatBits(std::uint32_t bits) {
  float result;
  static_assert(sizeof(result) == sizeof(bits), "engine API requires 32-bit floats");
  std::memcpy(&result, &bits, sizeof(result));
  return result;
}

inline std::uint32_t floatBits(float value) {
  std::uint32_t result;
  std::memcpy(&result, &value, sizeof(result));
  return result;
}

template <typename T>
Storage<T> readArgument(RiscvVm& vm, std::uint64_t word) {
  using Value = Bare<T>;
  if constexpr (std::is_same_v<Value, const char*> || HasHint<Value>::value) {
    if (!word) {
      return std::nullopt;
    }
    return readString(vm, word);
  } else if constexpr (std::is_same_v<Value, std::string>) {
    return readString(vm, word);
  } else if constexpr (Optional<Value>::value) {
    using Inner = typename Optional<Value>::Value;
    if (!word) {
      return std::nullopt;
    }
    return Value{readArgument<Inner>(vm, read32(vm, word))};
  } else if constexpr (std::is_same_v<Value, bool>) {
    if (word > 1) {
      throw std::runtime_error("invalid engine API boolean");
    }
    return word != 0;
  } else if constexpr (std::is_integral_v<Value>) {
    static_assert(sizeof(Value) == 4, "unsupported engine integer size");
    const auto bits = static_cast<std::uint32_t>(word);
    Value value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
  } else if constexpr (std::is_same_v<Value, float>) {
    return fromFloatBits(static_cast<std::uint32_t>(word));
  } else if constexpr (HasXY<Value>::value) {
    guestAddress(word);
    constexpr std::size_t count = HasW<Value>::value ? 4 : (HasZ<Value>::value ? 3 : 2);
    if (word > std::numeric_limits<std::size_t>::max() - count * 4) {
      throw std::runtime_error("invalid engine API vector");
    }
    Value result{};
    result.x = fromFloatBits(read32(vm, word));
    result.y = fromFloatBits(read32(vm, word + 4));
    if constexpr (HasZ<Value>::value) {
      result.z = fromFloatBits(read32(vm, word + 8));
    }
    if constexpr (HasW<Value>::value) {
      result.w = fromFloatBits(read32(vm, word + 12));
    }
    return result;
  } else {
    static_assert(!sizeof(Value), "unsupported engine API argument type");
  }
}

template <typename T>
decltype(auto) asArgument(Storage<T>& value) {
  using Value = Bare<T>;
  if constexpr (std::is_same_v<Value, const char*>) {
    return value ? value->c_str() : nullptr;
  } else if constexpr (HasHint<Value>::value) {
    // Transform updates retain Hint pointers after the host call returns.
    return Value{value ? "C script" : nullptr};
  } else {
    return (value);
  }
}

template <typename T>
std::uint64_t writeResult(RiscvVm& vm, T value, std::uint64_t address) {
  using Value = Bare<T>;
  if constexpr (Optional<Value>::value) {
    if (!value) {
      return 0;
    }
    if constexpr (std::is_same_v<typename Optional<Value>::Value, std::string>) {
      if (value->size() > 4095) {
        throw std::runtime_error("engine API result exceeds 4095 bytes");
      }
      if (address > std::numeric_limits<std::size_t>::max() - 8) {
        throw std::runtime_error("invalid engine API result pointer");
      }
      const auto buffer = read64(vm, address);
      const auto capacity = read64(vm, address + 8);
      if (capacity > 4096) {
        throw std::runtime_error("engine API result buffer exceeds 4096 bytes");
      }
      if (capacity) {
        const auto count = std::min<std::size_t>(value->size(), capacity - 1);
        std::string text = value->substr(0, count);
        text.push_back('\0');
        if (!writeMemory(vm, guestAddress(buffer), reinterpret_cast<const std::uint8_t*>(text.data()), text.size())) {
          throw std::runtime_error("invalid engine API result pointer");
        }
      }
      return (static_cast<std::uint64_t>(value->size()) << 1) | 1;
    } else {
      return (writeResult(vm, *value, address) << 1) | 1;
    }
  } else if constexpr (std::is_same_v<Value, bool>) {
    return value ? 1 : 0;
  } else if constexpr (std::is_integral_v<Value>) {
    static_assert(sizeof(Value) == 4, "unsupported engine integer size");
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
  } else if constexpr (std::is_same_v<Value, float>) {
    return floatBits(value);
  } else if constexpr (std::is_same_v<Value, double>) {
    std::uint64_t bits;
    static_assert(sizeof(value) == sizeof(bits), "engine API requires 64-bit doubles");
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
  } else if constexpr (HasXY<Value>::value) {
    constexpr std::size_t count = HasW<Value>::value ? 4 : (HasZ<Value>::value ? 3 : 2);
    std::uint32_t parts[count] = {};
    parts[0] = floatBits(value.x);
    parts[1] = floatBits(value.y);
    if constexpr (HasZ<Value>::value) {
      parts[2] = floatBits(value.z);
    }
    if constexpr (HasW<Value>::value) {
      parts[3] = floatBits(value.w);
    }
    std::uint8_t bytes[count * 4];
    for (std::size_t i = 0; i < count; ++i) {
      for (std::size_t j = 0; j < 4; ++j) bytes[i * 4 + j] = (parts[i] >> (j * 8)) & 0xff;
    }
    if (!writeMemory(vm, guestAddress(address), bytes, sizeof(bytes))) {
      throw std::runtime_error("invalid engine API result pointer");
    }
    return 0;
  } else {
    static_assert(!sizeof(Value), "unsupported engine API result type");
  }
}

template <typename Sequence>
struct InvokeAt;

template <std::size_t... Indices>
struct InvokeAt<std::index_sequence<Indices...>> {
  template <typename Result, typename... Args>
  static std::uint64_t call(RiscvVm& vm, Result (*function)(Args...),
                            const std::array<std::uint64_t, 6>& words) {
    if (!function) {
      throw std::runtime_error("engine API function is unavailable");
    }
    std::tuple<Storage<Args>...> arguments{readArgument<Args>(vm, words[Indices])...};
    if constexpr (std::is_void_v<Result>) {
      function(asArgument<Args>(std::get<Indices>(arguments))...);
      return 0;
    } else {
      return writeResult(vm, function(asArgument<Args>(std::get<Indices>(arguments))...), words[5]);
    }
  }
};

template <typename Result, typename... Args>
std::uint64_t invoke(RiscvVm& vm, Result (*function)(Args...), const std::array<std::uint64_t, 6>& words) {
  static_assert(sizeof...(Args) <= 5, "too many engine API arguments");
  return InvokeAt<std::index_sequence_for<Args...>>::call(vm, function, words);
}

template <typename Value>
std::pair<std::string, Value> readAttribute(RiscvVm& vm, std::uint64_t address) {
  if (!address || address > std::numeric_limits<std::size_t>::max() - 31) {
    throw std::runtime_error("invalid object attribute pointer");
  }
  std::uint8_t bytes[32];
  if (!readMemory(vm, static_cast<std::size_t>(address), bytes, sizeof(bytes))) {
    throw std::runtime_error("invalid object attribute pointer");
  }
  auto field = readString(vm, read64(vm, address));
  if (field.empty()) {
    throw std::runtime_error("object attribute field is empty");
  }
  const auto type = read32(vm, address + 8);
  const auto value = address + 16;
  switch (type) {
  case ATTR_STRING:
    return {std::move(field), Value(std::in_place_index<3>, readString(vm, read64(vm, value)))};
  case ATTR_FLOAT:
    return {std::move(field), Value(std::in_place_index<5>, fromFloatBits(read32(vm, value)))};
  case ATTR_BOOL:
    return {std::move(field), Value(std::in_place_index<6>, readArgument<bool>(vm, read32(vm, value)))};
  case ATTR_VEC2:
    return {std::move(field), Value(std::in_place_index<0>,
        readArgument<std::variant_alternative_t<0, Value>>(vm, value))};
  case ATTR_VEC3:
    return {std::move(field), Value(std::in_place_index<1>,
        readArgument<std::variant_alternative_t<1, Value>>(vm, value))};
  case ATTR_VEC4:
    return {std::move(field), Value(std::in_place_index<2>,
        readArgument<std::variant_alternative_t<2, Value>>(vm, value))};
  default:
    throw std::runtime_error("invalid object attribute type");
  }
}

}

namespace {

void rejectSyscall(riscv::Machine<riscv::RISCV64>&, std::size_t) {
  throw std::runtime_error("unknown guest host call");
}

}

std::uint64_t dispatchVmSyscalls(RiscvVm& guest, std::uint32_t id, const std::array<std::uint64_t, 6>& arguments){
    auto& api = *mainApi;
    if (id == 15 && !detail::readArgument<bool>(guest, arguments[2])) {
      throw std::runtime_error("setting local object scale is not supported");
    }
    switch (id) {
    case 1: return detail::invoke(guest, api.rootSceneId, arguments);
    case 2: return detail::invoke(guest, api.listSceneId, arguments);
    case 3: return detail::invoke(guest, api.gameobjExists, arguments);
    case 4: return detail::invoke(guest, api.groupId, arguments);
    case 5: return detail::invoke(guest, api.removeObjectById, arguments);
    case 6: return detail::invoke(guest, api.removeByGroupId, arguments);
    case 7: return detail::invoke(guest, api.getParent, arguments);
    case 8: return detail::invoke(guest, api.makeParent, arguments);
    case 9: return detail::invoke(guest, api.getGameObjectByName, arguments);
    case 10: return detail::invoke(guest, api.getGameObjectPos, arguments);
    case 11: return detail::invoke(guest, api.getGameObjectRotation, arguments);
    case 12: return detail::invoke(guest, api.getGameObjectScale, arguments);
    case 13: return detail::invoke(guest, api.setGameObjectPosition, arguments);
    case 14: return detail::invoke(guest, api.setGameObjectRot, arguments);
    case 15: return detail::invoke(guest, api.setGameObjectScale, arguments);
    case 16: return detail::invoke(guest, api.getPhysicsVelocity, arguments);
    case 17: return detail::invoke(guest, api.setPhysicsVelocity, arguments);
    case 18: return detail::invoke(guest, api.applyImpulse, arguments);
    case 19: return detail::invoke(guest, api.applyImpulseRel, arguments);
    case 20: return detail::invoke(guest, api.clearImpulse, arguments);
    case 21: return detail::invoke(guest, api.applyForce, arguments);
    case 22: return detail::invoke(guest, api.applyTorque, arguments);
    case 23: return detail::invoke(guest, api.moveDefaultCameraAbs, arguments);
    case 24: return detail::invoke(guest, api.setDefaultCameraRotation, arguments);
    case 25: return detail::invoke(guest, api.moveRelative, arguments);
    case 26: return detail::invoke(guest, api.moveRelativeVec, arguments);
    case 27: return detail::invoke(guest, api.orientationFromPos, arguments);
    case 28: return detail::invoke(guest, api.setFrontDelta, arguments);
    case 29: return detail::invoke(guest, api.positionToNdi, arguments);
    case 30: return detail::invoke(guest, api.setUpdateDynamicBodiesPositionsBasedOnParent, arguments);
    case 31: return detail::invoke(guest, api.stopAnimation, arguments);
    case 32: return detail::invoke(guest, api.setAnimationPose, arguments);
    case 33: return detail::invoke(guest, api.clearAnimationPose, arguments);
    case 34: return detail::invoke(guest, api.animationLength, arguments);
    case 35: return detail::invoke(guest, api.stopClipById, arguments);
    case 36: return detail::invoke(guest, api.timeSeconds, arguments);
    case 37: return detail::invoke(guest, api.timeElapsed, arguments);
    case 38: return detail::invoke(guest, api.currentFrame, arguments);
    case 39: return detail::invoke(guest, api.setParticleState, arguments);
    case 40: return detail::invoke(guest, api.createFixedConstraint, arguments);
    case 41: return detail::invoke(guest, api.createPointConstraint, arguments);
    case 42: return detail::invoke(guest, api.createHingeConstraint, arguments);
    case 43: return detail::invoke(guest, api.physicsLayer, arguments);
    case 44: return detail::invoke(guest, api.prefabId, arguments);
    case 45: return detail::invoke(guest, api.setGlobalLight, arguments);
    case 46: return detail::invoke(guest, api.applyVertexLighting, arguments);
    case 47: return detail::invoke(guest, api.freeLine, arguments);
    case 48: return detail::invoke(guest, api.bindTexture, arguments);
    case 49: return detail::invoke(guest, api.unbindTexture, arguments);
    case 50: return detail::invoke(guest, api.unloadShader, arguments);
    case 51: return detail::invoke(guest, api.click, arguments);
    case 52: return detail::invoke(guest, api.moveMouse, arguments);
    case 53: return detail::invoke(guest, api.setSoundPitch, arguments);
    case 54: return detail::invoke(guest, api.setSoundVolume, arguments);
    case 55: return detail::invoke(guest, api.getClipByName, arguments);
    case 56: return detail::invoke(guest, api.playClipById, arguments);
    case 57: return detail::invoke(guest, api.stopClip, arguments);
    case 58: return detail::invoke(guest, api.playClip, arguments);
    case 59: return detail::invoke(guest, api.getActiveCamera, arguments);
    case 60: return detail::invoke(guest, api.setActiveCamera, arguments);
    case 61: return detail::invoke(guest, api.getMainOctreeId, arguments);
    case 62: return detail::invoke(guest, api.setVoxelLighting, arguments);
    case 63: return detail::invoke(guest, api.sceneIdByName, arguments);
    case 64: return detail::invoke(guest, api.sceneNameById, arguments);
    case 65: return detail::invoke(guest, api.getGameObjNameForId, arguments);
    case 66: return detail::invoke(guest, api.shaderByName, arguments);
    case 67: return detail::invoke(guest, api.getTextureSamplerId, arguments);
    case 68: return detail::invoke(guest, api.getTextureSize, arguments);
    case 69: return detail::invoke(guest, api.moveCameraTo, arguments);
    case 70:
      if (!api.sendNotifyMessage) {
        throw std::runtime_error("engine API function is unavailable");
      }
      api.sendNotifyMessage("alert", std::any(detail::readString(guest, arguments[0])));
      return 0;
    case 71:
      if (!api.drawText) {
        throw std::runtime_error("engine API function is unavailable");
      }
      api.drawText(detail::readString(guest, arguments[0]),
                   detail::readArgument<float>(guest, arguments[1]),
                   detail::readArgument<float>(guest, arguments[2]),
                   detail::readArgument<unsigned int>(guest, arguments[3]),
                   false, std::nullopt, std::nullopt, true, std::nullopt,
                   std::nullopt, std::nullopt, std::nullopt);
      return 0;
    case 72: return detail::invoke(guest, api.renameGameObject, arguments);
    case 73: {
      if (!api.makeObjectAttr || !api.listScenes || !api.rootSceneId) {
        throw std::runtime_error("engine API function is unavailable");
      }
      const auto scene = detail::readArgument<std::int32_t>(guest, arguments[0]);
      const auto scenes = api.listScenes(std::nullopt);
      if (scene != api.rootSceneId() && std::find(scenes.begin(), scenes.end(), scene) == scenes.end()) {
        throw std::runtime_error("engine API scene does not exist");
      }
      auto name = detail::readString(guest, arguments[1]);
      if (name.empty()) {
        throw std::runtime_error("object name is empty");
      }
      if (arguments[3] > 64) {
        throw std::runtime_error("too many object attributes");
      }
      using Args = typename detail::FunctionArguments<decltype(api.makeObjectAttr)>::Types;
      using Attributes = detail::Bare<std::tuple_element_t<2, Args>>;
      using Submodels = detail::Bare<std::tuple_element_t<3, Args>>;
      using Value = typename decltype(Attributes{}.attr)::mapped_type;
      Attributes attributes{};
      const auto count = static_cast<std::size_t>(arguments[3]);
      const auto address = arguments[2];
      if (count && (!address || address > std::numeric_limits<std::size_t>::max() - count * 32)) {
        throw std::runtime_error("invalid object attribute pointer");
      }
      for (std::size_t i = 0; i < count; ++i) {
        auto attribute = detail::readAttribute<Value>(guest, address + i * 32);
        if (!attributes.attr.emplace(std::move(attribute)).second) {
          throw std::runtime_error("duplicate object attribute field");
        }
      }
      Submodels submodels{};
      return detail::writeResult(guest, api.makeObjectAttr(scene, std::move(name),
                                                           attributes, submodels), 0);
    }
    case 74: {
      if (!api.setSingleGameObjectAttr) {
        throw std::runtime_error("engine API function is unavailable");
      }
      using Args = typename detail::FunctionArguments<decltype(api.setSingleGameObjectAttr)>::Types;
      using Value = detail::Bare<std::tuple_element_t<2, Args>>;
      auto attribute = detail::readAttribute<Value>(guest, arguments[1]);
      api.setSingleGameObjectAttr(detail::readArgument<std::int32_t>(guest, arguments[0]),
                                  attribute.first.c_str(), std::move(attribute.second));
      return 0;
    }
    default: throw std::runtime_error("unknown engine API function");
    }
}

namespace {

void initializeSyscalls() {
  static std::once_flag initialized;
  std::call_once(initialized, [] {
    riscv::Machine<riscv::RISCV64>::syscall_handlers = riscv::Machine<riscv::RISCV64>::initialize_syscalls();
    riscv::Machine<riscv::RISCV64>::on_unhandled_syscall = rejectSyscall;
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(93, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.stop();
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(400, [](riscv::Machine<riscv::RISCV64>& machine) {
      auto* vm = machine.get_userdata<RiscvVm>();
      vm->output->put(static_cast<char>(static_cast<unsigned char>(machine.sysarg<int>(0))));
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(402, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.get_userdata<RiscvVm>()->output->flush();
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(403, [](riscv::Machine<riscv::RISCV64>&) {
      throw std::runtime_error("unsupported modprint format");
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(404, [](riscv::Machine<riscv::RISCV64>& machine) {
      auto& vm = *machine.get_userdata<RiscvVm>();
 
      const auto id = machine.sysarg<std::uint64_t>(0);
      const auto address = machine.sysarg<std::uint64_t>(1);
      if (id > std::numeric_limits<std::uint32_t>::max() ||
          address > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error("invalid engine API call");
      }
      std::array<std::uint8_t, 48> bytes{};
      if (!readMemory(vm, static_cast<std::size_t>(address), bytes.data(), bytes.size())) {
        throw std::runtime_error("invalid engine API arguments");
      }
      std::array<std::uint64_t, 6> args{};
      for (std::size_t i = 0; i < args.size(); ++i) {
        for (std::size_t j = 0; j < 8; ++j) {
          args[i] |= static_cast<std::uint64_t>(bytes[i * 8 + j]) << (j * 8);
        }
      }
      machine.cpu.reg(10) = dispatchVmSyscalls(vm, static_cast<std::uint32_t>(id), args);
    });
    riscv::Machine<riscv::RISCV64>::install_syscall_handler(405, [](riscv::Machine<riscv::RISCV64>& machine) {
      machine.get_userdata<RiscvVm>()->yieldRequested = true;
    });
  });
}

riscv::MachineOptions<riscv::RISCV64> optionsFor(scripting::VmLimits limits) {
  if (limits.memoryBytes < 4096) {
    throw std::invalid_argument("RISC-V guest memory limit must be at least 4096 bytes");
  }
  riscv::MachineOptions<riscv::RISCV64> options;
  options.memory_max = limits.memoryBytes;
  options.stack_size = static_cast<std::uint32_t>(std::min<std::size_t>(limits.memoryBytes / 2, 1024 * 1024));
  options.stack_size &= ~std::uint32_t(15);
  options.execute_segment_memory_max = limits.memoryBytes;
  options.use_memory_arena = false;
  options.use_shared_execute_segments = false;
  options.use_shared_rodata = false;
  return options;
}

} // namespace

struct RiscvMachine {
  std::string binary;
  std::unique_ptr<riscv::Machine<riscv::RISCV64>> machine;
};

void RiscvMachineDeleter::operator()(RiscvMachine* machine) const {
  delete machine;
}

void init(RiscvVm& vm, std::string program, std::ostream& output, scripting::VmLimits limits) {
  auto machine = std::unique_ptr<RiscvMachine, RiscvMachineDeleter>(new RiscvMachine);
  machine->binary = std::move(program);
  machine->machine = std::make_unique<riscv::Machine<riscv::RISCV64>>(std::string_view(machine->binary), optionsFor(limits));
  initializeSyscalls();
  vm = {};
  vm.machine = std::move(machine);
  vm.output = &output;
  vm.memoryLimit = limits.memoryBytes - limits.memoryBytes % 4096;
  vm.stackLimit = limits.maxStackValues;
}

scripting::RunResult run(RiscvVm& vm, std::uint64_t fuel) {
  using scripting::RunResult;
  if (vm.error) {
    return RunResult::Faulted;
  }
  if (vm.isHalted) {
    return RunResult::Halted;
  }
  if (vm.isSuspended || vm.suspendRequested) {
    vm.isSuspended = true;
    vm.suspendRequested = false;
    return RunResult::Suspended;
  }
  if (!fuel) {
    return RunResult::OutOfFuel;
  }
  try {
    auto& machine = *vm.machine->machine;
    machine.set_userdata(&vm);
    machine.set_instruction_counter(0);
    machine.set_max_instructions(std::numeric_limits<std::uint64_t>::max());
    for (std::uint64_t i = 0; i < fuel; ++i) {
      ++vm.instructions;
      machine.cpu.step_one();
      if (machine.max_instructions() == 0) {
        vm.isHalted = true;
        const auto result = static_cast<std::int32_t>(machine.cpu.reg(10));
        if (vm.stack.size() >= vm.stackLimit) {
          vm.error = "stack limit exceeded";
          vm.isHalted = false;
          return RunResult::Faulted;
        }
        vm.stack.push_back(result);
        return RunResult::Halted;
      }
      if (vm.suspendRequested) {
        vm.suspendRequested = false;
        vm.isSuspended = true;
        vm.yieldRequested = false;
        return RunResult::Suspended;
      }
      if (vm.yieldRequested) {
        vm.yieldRequested = false;
        return RunResult::Yielded;
      }
    }
    return RunResult::OutOfFuel;
  } catch (const riscv::MachineException& error) {
    vm.error = std::string(error.what()) + " (address " + std::to_string(error.data()) +
               ", pc " + std::to_string(vm.machine->machine->cpu.pc()) + ")";
    return RunResult::Faulted;
  } catch (const std::exception& error) {
    vm.error = error.what();
    return RunResult::Faulted;
  }
}

void requestSuspend(RiscvVm& vm) {
  vm.suspendRequested = true;
}

void resume(RiscvVm& vm) {
  vm.isSuspended = false;
  vm.suspendRequested = false;
}

bool readMemory(const RiscvVm& vm, std::size_t address, std::uint8_t* destination, std::size_t size) {
  if (!destination || size > vm.memoryLimit ||
      address > std::numeric_limits<std::size_t>::max() - size) {
    return false;
  }
  try {
    vm.machine->machine->memory.memcpy_out(destination, address, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

bool writeMemory(RiscvVm& vm, std::size_t address, const std::uint8_t* source, std::size_t size) {
  if (!source || size > vm.memoryLimit || address > std::numeric_limits<std::size_t>::max() - size) {
    return false;
  }
  try {
    vm.machine->machine->memory.memcpy(address, source, size);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

} // namespace modengine::cvm
