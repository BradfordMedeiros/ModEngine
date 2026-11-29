#ifndef MODENGINE_SCRIPT_EXAMPLE_ENGINE_BINDINGS_H
#define MODENGINE_SCRIPT_EXAMPLE_ENGINE_BINDINGS_H

#include "host_binding.h"

#include <cstring>
#include <limits>
#include <string>

namespace modengine::scripting {

enum class ExampleHostCall : std::int32_t {
  RootSceneId = 1,
  ObjectExists = 2,
  FindObject = 3,
  ObjectPosition = 4,
};

// Api may be CustomApiBindings or a compatible test double. It must outlive vm.
template <typename Api>
void bindExampleEngineApi(Vm& vm, Api& api) {
  const auto id = [](ExampleHostCall call) { return static_cast<std::int32_t>(call); };

  bindHostFunction<std::int32_t>(vm, id(ExampleHostCall::RootSceneId), [&api]() {
    return api.rootSceneId();
  });
  bindHostFunction<bool, std::int32_t>(vm, id(ExampleHostCall::ObjectExists),
      [&api](std::int32_t objectId) { return api.gameobjExists(objectId); });

  // Stack: name address, byte length, scene ID -> found flag, object ID.
  vm.registerHost(id(ExampleHostCall::FindObject), [&api](Vm& current, std::int32_t) {
    if (current.stack().size() < 3) {
      current.fail("find object requires address, length, and scene ID");
      return HostResult::Fault;
    }
    const auto start = current.stack().size() - 3;
    const auto address = current.stack()[start];
    const auto length = current.stack()[start + 1];
    const auto scene = current.stack()[start + 2];
    if (address < 0 || length < 0 || length > 4096 ||
        static_cast<std::size_t>(address) > current.memorySize() ||
        static_cast<std::size_t>(length) > current.memorySize() - static_cast<std::size_t>(address)) {
      current.fail("invalid object name in VM memory");
      return HostResult::Fault;
    }
    std::string name(static_cast<std::size_t>(length), '\0');
    if (!current.readMemory(static_cast<std::size_t>(address),
                            reinterpret_cast<std::uint8_t*>(name.data()), name.size())) {
      current.fail("invalid object name in VM memory");
      return HostResult::Fault;
    }
    const auto object = api.getGameObjectByName(name, scene);
    for (int i = 0; i < 3; ++i) {
      current.popValue();
    }
    current.pushValue(object.has_value() ? 1 : 0);
    current.pushValue(object.has_value() ? *object : 0);
    return HostResult::Continue;
  });

  // Stack: object ID, world-space flag, destination address -> no result.
  vm.registerHost(id(ExampleHostCall::ObjectPosition), [&api](Vm& current, std::int32_t) {
    if (current.stack().size() < 3) {
      current.fail("object position requires ID, space flag, and address");
      return HostResult::Fault;
    }
    const auto start = current.stack().size() - 3;
    const auto object = current.stack()[start];
    const auto world = current.stack()[start + 1];
    const auto address = current.stack()[start + 2];
    if ((world != 0 && world != 1) || address < 0 ||
        static_cast<std::size_t>(address) > current.memorySize() ||
        current.memorySize() - static_cast<std::size_t>(address) < 12) {
      current.fail("invalid object position arguments");
      return HostResult::Fault;
    }
    if (!api.gameobjExists(object)) {
      current.fail("object does not exist");
      return HostResult::Fault;
    }
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
                  "position encoding requires IEEE 754 float32");
    const auto position = api.getGameObjectPos(object, world != 0, "script example");
    const float values[] = {position.x, position.y, position.z};
    std::uint8_t bytes[12];
    for (std::size_t i = 0; i < 3; ++i) {
      std::uint32_t bits;
      std::memcpy(&bits, &values[i], sizeof(bits));
      for (std::size_t byte = 0; byte < 4; ++byte) {
        bytes[i * 4 + byte] = static_cast<std::uint8_t>(bits >> (byte * 8));
      }
    }
    current.writeMemory(static_cast<std::size_t>(address), bytes, sizeof(bytes));
    for (int i = 0; i < 3; ++i) {
      current.popValue();
    }
    return HostResult::Continue;
  });
}

} // namespace modengine::scripting

#endif
