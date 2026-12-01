#ifndef MODENGINE_SCRIPT_HOST_BINDING_H
#define MODENGINE_SCRIPT_HOST_BINDING_H

#include "bytecode_vm.h"

#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace modengine::scripting {

namespace detail {

template <typename T>
constexpr bool supportedHostValue =
    std::is_same_v<T, std::int32_t> || std::is_same_v<T, bool>;

template <typename T>
bool validHostValue(std::int32_t value) {
  if constexpr (std::is_same_v<T, bool>) {
    return value == 0 || value == 1;
  }
  return true;
}

template <typename... Args, std::size_t... Indices>
std::tuple<Args...> readHostArguments(
    Vm& vm, std::size_t start, std::index_sequence<Indices...>) {
  return std::tuple<Args...>{static_cast<Args>(vm.stack()[start + Indices])...};
}

template <typename... Args, std::size_t... Indices>
bool validHostArguments(
    Vm& vm, std::size_t start, std::index_sequence<Indices...>) {
  return (validHostValue<Args>(vm.stack()[start + Indices]) && ...);
}

} // namespace detail

// Arguments are pushed left-to-right; non-void results are pushed onto the stack.
template <typename Result, typename... Args, typename Function>
void bindHostFunction(Vm& vm, std::int32_t id, Function&& function) {
  static_assert(std::is_void_v<Result> || detail::supportedHostValue<Result>,
                "host result must be void, int32_t, or bool");
  static_assert((detail::supportedHostValue<Args> && ...),
                "host arguments must be int32_t or bool");
  std::function<Result(Args...)> callable(std::forward<Function>(function));
  vm.registerHost(id, [callable = std::move(callable)](Vm& current, std::int32_t) {
    constexpr std::size_t count = sizeof...(Args);
    if (current.stack().size() < count) {
      current.fail("host function requires more stack arguments");
      return HostResult::Fault;
    }
    if constexpr (!std::is_void_v<Result> && count == 0) {
      if (!current.canPushValue()) {
        current.fail("stack limit exceeded");
        return HostResult::Fault;
      }
    }
    const std::size_t start = current.stack().size() - count;
    const auto indices = std::index_sequence_for<Args...>{};
    if (!detail::validHostArguments<Args...>(current, start, indices)) {
      current.fail("invalid host function argument");
      return HostResult::Fault;
    }
    auto arguments = detail::readHostArguments<Args...>(current, start, indices);
    for (std::size_t i = 0; i < count; ++i) {
      current.popValue();
    }
    if constexpr (std::is_void_v<Result>) {
      std::apply(callable, arguments);
    } else {
      const auto result = std::apply(callable, arguments);
      if (!current.pushValue(static_cast<std::int32_t>(result))) {
        return HostResult::Fault;
      }
    }
    return HostResult::Continue;
  });
}

} // namespace modengine::scripting

#endif
