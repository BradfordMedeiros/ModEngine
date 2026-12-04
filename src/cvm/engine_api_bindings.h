#ifndef MODENGINE_CVM_ENGINE_API_BINDINGS_H
#define MODENGINE_CVM_ENGINE_API_BINDINGS_H

#include "riscv_vm.h"

#include <algorithm>
#include <array>
#include <any>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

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
#define MOD_ATTR_TYPE(NAME, ID) ATTR_##NAME = ID,
#include "include/modengine_api.def"
#undef MOD_ATTR_TYPE
};

template <typename T>
using Storage = std::conditional_t<std::is_same_v<Bare<T>, const char*> ||
                                   HasHint<Bare<T>>::value, std::optional<std::string>, Bare<T>>;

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

template <typename Result, typename... Args, std::size_t... Indices>
std::uint64_t invoke(RiscvVm& vm, Result (*function)(Args...),
                     const std::array<std::uint64_t, 6>& words,
                     std::index_sequence<Indices...>) {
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

template <typename Result, typename... Args>
std::uint64_t invoke(RiscvVm& vm, Result (*function)(Args...),
                     const std::array<std::uint64_t, 6>& words) {
  static_assert(sizeof...(Args) <= 5, "too many engine API arguments");
  return invoke(vm, function, words, std::index_sequence_for<Args...>{});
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

} // namespace detail

// The API object and its engine resources must outlive the VM.
template <typename Api>
void bindEngineApi(RiscvVm& vm, Api& api) {
  vm.dispatcher = [&api](RiscvVm& guest, std::uint32_t id,
                              const std::array<std::uint64_t, 6>& arguments) -> std::uint64_t {
    switch (id) {
    case 2: case 4: case 5: case 7: case 8:
    case 10: case 11: case 12: case 13: case 14: case 15:
    case 16: case 17: case 18: case 19: case 20: case 21: case 22:
    case 31: case 32: case 33: case 34: case 35: case 39:
    case 40: case 41: case 42: case 43: case 44:
    case 53: case 54: case 56: case 69: case 72: case 74:
      if (!api.gameobjExists ||
          !api.gameobjExists(detail::readArgument<std::int32_t>(guest, arguments[0]))) {
        throw std::runtime_error("engine API object does not exist");
      }
      break;
    default: break;
    }
    if (id == 8 || id == 40 || id == 41 || id == 42) {
      if (!api.gameobjExists(detail::readArgument<std::int32_t>(guest, arguments[1]))) {
        throw std::runtime_error("engine API object does not exist");
      }
    }
    if (id == 15 && !detail::readArgument<bool>(guest, arguments[2])) {
      throw std::runtime_error("setting local object scale is not supported");
    }
    switch (id) {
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
    case 75: {
      if (!api.raycastClosestPoint) {
        throw std::runtime_error("engine API function is unavailable");
      }
      const auto position = detail::readArgument<glm::vec3>(guest, arguments[0]);
      const auto direction = detail::readArgument<glm::quat>(guest, arguments[1]);
      const auto maxDistance = detail::readArgument<float>(guest, arguments[2]);
      const auto mask = detail::readArgument<std::optional<int>>(guest, arguments[3]);
      return detail::writeResult(guest, api.raycastClosestPoint(position, direction, maxDistance, mask),
                                 arguments[5]);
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
#define MOD_BIND0(ID, NAME, RET) case ID: return detail::invoke(guest, api.NAME, arguments);
#define MOD_BIND1(ID, NAME, RET, A) MOD_BIND0(ID, NAME, RET)
#define MOD_BIND2(ID, NAME, RET, A, B) MOD_BIND0(ID, NAME, RET)
#define MOD_BIND3(ID, NAME, RET, A, B, C) MOD_BIND0(ID, NAME, RET)
#define MOD_BIND4(ID, NAME, RET, A, B, C, D) MOD_BIND0(ID, NAME, RET)
#define MOD_BIND5(ID, NAME, RET, A, B, C, D, E) MOD_BIND0(ID, NAME, RET)
#include "include/modengine_api.def"
#undef MOD_BIND0
#undef MOD_BIND1
#undef MOD_BIND2
#undef MOD_BIND3
#undef MOD_BIND4
#undef MOD_BIND5
    default: throw std::runtime_error("unknown engine API function");
    }
  };
}

} // namespace modengine::cvm

#endif
