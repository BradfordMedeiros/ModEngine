#include "riscv_vm.h"

#include <libriscv/machine.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <utility>

extern CustomApiBindings* mainApi;
extern AdditionalVmSysCalls additionalVmSysCalls;

namespace modengine::cvm {
namespace detail {

std::size_t guestAddress(std::uint64_t address) {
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

std::string readString(RiscvVm& vm, std::uint64_t address) {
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

inline void store32(std::uint8_t* bytes, std::uint32_t value) {
  for (std::size_t i = 0; i < 4; ++i) {
    bytes[i] = static_cast<std::uint8_t>(value >> (i * 8));
  }
}

inline void store64(std::uint8_t* bytes, std::uint64_t value) {
  for (std::size_t i = 0; i < 8; ++i) {
    bytes[i] = static_cast<std::uint8_t>(value >> (i * 8));
  }
}

std::int32_t readInt32(std::uint64_t word) {
  const auto bits = static_cast<std::uint32_t>(word);
  std::int32_t value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

inline unsigned int readUInt32(std::uint64_t word) {
  return static_cast<unsigned int>(static_cast<std::uint32_t>(word));
}

inline bool readBool(std::uint64_t word) {
  if (word > 1) {
    throw std::runtime_error("invalid engine API boolean");
  }
  return word != 0;
}

inline float readFloat(std::uint64_t word) {
  return fromFloatBits(static_cast<std::uint32_t>(word));
}

inline void validateVectorAddress(std::uint64_t address, std::size_t components) {
  guestAddress(address);
  if (address > std::numeric_limits<std::size_t>::max() - components * sizeof(float)) {
    throw std::runtime_error("invalid engine API vector");
  }
}

inline glm::vec2 readVec2(RiscvVm& vm, std::uint64_t address) {
  validateVectorAddress(address, 2);
  return glm::vec2(fromFloatBits(read32(vm, address)),
                   fromFloatBits(read32(vm, address + 4)));
}

glm::vec3 readVec3(RiscvVm& vm, std::uint64_t address) {
  validateVectorAddress(address, 3);
  return glm::vec3(fromFloatBits(read32(vm, address)),
                   fromFloatBits(read32(vm, address + 4)),
                   fromFloatBits(read32(vm, address + 8)));
}

inline glm::vec4 readVec4(RiscvVm& vm, std::uint64_t address) {
  validateVectorAddress(address, 4);
  return glm::vec4(fromFloatBits(read32(vm, address)),
                   fromFloatBits(read32(vm, address + 4)),
                   fromFloatBits(read32(vm, address + 8)),
                   fromFloatBits(read32(vm, address + 12)));
}

inline glm::quat readQuat(RiscvVm& vm, std::uint64_t address) {
  validateVectorAddress(address, 4);
  glm::quat result{};
  result.x = fromFloatBits(read32(vm, address));
  result.y = fromFloatBits(read32(vm, address + 4));
  result.z = fromFloatBits(read32(vm, address + 8));
  result.w = fromFloatBits(read32(vm, address + 12));
  return result;
}

inline std::optional<int> readOptionalInt(RiscvVm& vm, std::uint64_t address) {
  if (!address) {
    return std::nullopt;
  }
  return static_cast<int>(readInt32(read32(vm, address)));
}

inline std::optional<float> readOptionalFloat(RiscvVm& vm, std::uint64_t address) {
  if (!address) {
    return std::nullopt;
  }
  return readFloat(read32(vm, address));
}

inline std::optional<std::string> readOptionalString(RiscvVm& vm,
                                                      std::uint64_t address) {
  if (!address) {
    return std::nullopt;
  }
  return readString(vm, address);
}

inline Hint readHint(RiscvVm& vm, std::uint64_t address) {
  const auto hint = readOptionalString(vm, address);
  return Hint{hint ? "C script" : nullptr};
}

inline std::uint64_t encodeOptionalResult(std::uint64_t value) {
  return (value << 1) | 1;
}

inline std::uint64_t writeFloatComponents(RiscvVm& vm, const float* components,
                                          std::size_t count, std::uint64_t address) {
  std::uint8_t bytes[16];
  for (std::size_t i = 0; i < count; ++i) {
    const auto bits = floatBits(components[i]);
    for (std::size_t j = 0; j < 4; ++j) {
      bytes[i * 4 + j] = static_cast<std::uint8_t>(bits >> (j * 8));
    }
  }
  if (!writeMemory(vm, guestAddress(address), bytes, count * 4)) {
    throw std::runtime_error("invalid engine API result pointer");
  }
  return 0;
}

inline std::uint64_t writeResult(RiscvVm&, bool value, std::uint64_t) {
  return value ? 1 : 0;
}

std::uint64_t writeResult(RiscvVm&, std::int32_t value, std::uint64_t) {
  std::uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}

inline std::uint64_t writeResult(RiscvVm&, unsigned int value, std::uint64_t) {
  static_assert(sizeof(value) == sizeof(std::uint32_t),
                "engine API requires 32-bit unsigned integers");
  return static_cast<std::uint32_t>(value);
}

inline std::uint64_t writeResult(RiscvVm&, float value, std::uint64_t) {
  return floatBits(value);
}

inline std::uint64_t writeResult(RiscvVm&, double value, std::uint64_t) {
  std::uint64_t bits;
  static_assert(sizeof(value) == sizeof(bits), "engine API requires 64-bit doubles");
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}

inline std::uint64_t writeResult(RiscvVm& vm, glm::vec2 value,
                                 std::uint64_t address) {
  const float components[] = {value.x, value.y};
  return writeFloatComponents(vm, components, 2, address);
}

inline std::uint64_t writeResult(RiscvVm& vm, glm::vec3 value,
                                 std::uint64_t address) {
  const float components[] = {value.x, value.y, value.z};
  return writeFloatComponents(vm, components, 3, address);
}

inline std::uint64_t writeResult(RiscvVm& vm, glm::vec4 value,
                                 std::uint64_t address) {
  const float components[] = {value.x, value.y, value.z, value.w};
  return writeFloatComponents(vm, components, 4, address);
}

inline std::uint64_t writeResult(RiscvVm& vm, glm::quat value,
                                 std::uint64_t address) {
  const float components[] = {value.x, value.y, value.z, value.w};
  return writeFloatComponents(vm, components, 4, address);
}

std::uint64_t writeResult(RiscvVm& vm, std::optional<std::int32_t> value, std::uint64_t address) {
  return value ? encodeOptionalResult(writeResult(vm, *value, address)) : 0;
}

inline std::uint64_t writeResult(RiscvVm& vm, std::optional<unsigned int> value,
                                 std::uint64_t address) {
  return value ? encodeOptionalResult(writeResult(vm, *value, address)) : 0;
}

inline std::uint64_t writeResult(RiscvVm& vm, std::optional<float> value,
                                 std::uint64_t address) {
  return value ? encodeOptionalResult(writeResult(vm, *value, address)) : 0;
}

std::uint64_t writeResult(RiscvVm& vm, std::optional<glm::vec3> value,
                          std::uint64_t address) {
  return value ? encodeOptionalResult(writeResult(vm, *value, address)) : 0;
}

std::uint64_t writeResult(RiscvVm& vm, std::optional<std::string> value, std::uint64_t address) {
  if (!value) {
    return 0;
  }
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
    if (!writeMemory(vm, guestAddress(buffer),
                     reinterpret_cast<const std::uint8_t*>(text.data()), text.size())) {
      throw std::runtime_error("invalid engine API result pointer");
    }
  }
  return encodeOptionalResult(value->size());
}


enum AttributeType : std::uint32_t {
  ATTR_STRING = 1,
  ATTR_FLOAT = 2,
  ATTR_BOOL = 3,
  ATTR_VEC2 = 4,
  ATTR_VEC3 = 5,
  ATTR_VEC4 = 6,
};
inline std::pair<std::string, AttributeValue> readAttribute(RiscvVm& vm, std::uint64_t address) {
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
    return {std::move(field),
            AttributeValue(std::in_place_index<3>, readString(vm, read64(vm, value)))};
  case ATTR_FLOAT:
    return {std::move(field),
            AttributeValue(std::in_place_index<5>, fromFloatBits(read32(vm, value)))};
  case ATTR_BOOL:
    return {std::move(field),
            AttributeValue(std::in_place_index<6>, readBool(read32(vm, value)))};
  case ATTR_VEC2:
    return {std::move(field),
            AttributeValue(std::in_place_index<0>, readVec2(vm, value))};
  case ATTR_VEC3:
    return {std::move(field),
            AttributeValue(std::in_place_index<1>, readVec3(vm, value))};
  case ATTR_VEC4:
    return {std::move(field),
            AttributeValue(std::in_place_index<2>, readVec4(vm, value))};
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
    switch (id) {
    case 1:
      return detail::writeResult(guest, api.rootSceneId(), arguments[5]);
    case 2:
      return detail::writeResult(guest, api.listSceneId(detail::readInt32(arguments[0])), arguments[5]);
    case 3:
      return detail::writeResult(guest, api.gameobjExists(detail::readInt32(arguments[0])), arguments[5]);
    case 4:
      return detail::writeResult(guest, api.groupId(detail::readInt32(arguments[0])), arguments[5]);
    case 5:
      api.removeObjectById(detail::readInt32(arguments[0]));
      return 0;
    case 6:
      api.removeByGroupId(detail::readInt32(arguments[0]));
      return 0;
    case 7:
      return detail::writeResult(guest, api.getParent(detail::readInt32(arguments[0])), arguments[5]);
    case 8:
      api.makeParent(detail::readInt32(arguments[0]), detail::readInt32(arguments[1]));
      return 0;
    case 9:
      return detail::writeResult(guest, api.getGameObjectByName(detail::readString(guest, arguments[0]), detail::readInt32(arguments[1])), arguments[5]);
    case 10: {
      auto hint = detail::readOptionalString(guest, arguments[2]);
      auto position = api.getGameObjectPos(detail::readInt32(arguments[0]), detail::readBool(arguments[1]), hint ? hint->c_str() : nullptr);

      std::cout << "script owner: inside: " << print(position) << std::endl;
      return detail::writeResult(guest, position, arguments[5]);
    }
    case 11: {
      auto hint = detail::readOptionalString(guest, arguments[2]);
      return detail::writeResult(guest, api.getGameObjectRotation(
          detail::readInt32(arguments[0]),
          detail::readBool(arguments[1]),
          hint ? hint->c_str() : nullptr), arguments[5]);
    }
    case 12:
      return detail::writeResult(guest, api.getGameObjectScale(
          detail::readInt32(arguments[0]),
          detail::readBool(arguments[1])), arguments[5]);
    case 13: {
      auto hint = detail::readHint(guest, arguments[3]);
      api.setGameObjectPosition(detail::readInt32(arguments[0]),
          detail::readVec3(guest, arguments[1]),
          detail::readBool(arguments[2]),
          hint);
      return 0;
    }
    case 14: {
      auto hint = detail::readHint(guest, arguments[3]);
      api.setGameObjectRot(detail::readInt32(arguments[0]),  detail::readQuat(guest, arguments[1]), detail::readBool(arguments[2]), hint);
      return 0;
    }
    case 15:
      api.setGameObjectScale(detail::readInt32(arguments[0]),
          detail::readVec3(guest, arguments[1]),
          detail::readBool(arguments[2]));
      return 0;
    case 16:
      return detail::writeResult(guest, api.getPhysicsVelocity(detail::readInt32(arguments[0])), arguments[5]);
    case 17:
      api.setPhysicsVelocity(detail::readInt32(arguments[0]), detail::readVec3(guest, arguments[1]));
      return 0;
    case 18:
      api.applyImpulse(detail::readInt32(arguments[0]), detail::readVec3(guest, arguments[1]));
      return 0;
    case 19:
      api.applyImpulseRel(detail::readInt32(arguments[0]), detail::readVec3(guest, arguments[1]));
      return 0;
    case 20:
      api.clearImpulse(detail::readInt32(arguments[0]));
      return 0;
    case 21:
      api.applyForce(detail::readInt32(arguments[0]), detail::readVec3(guest, arguments[1]));
      return 0;
    case 22:
      api.applyTorque(detail::readInt32(arguments[0]), detail::readVec3(guest, arguments[1]));
      return 0;
    case 23:
      api.moveDefaultCameraAbs(detail::readVec3(guest, arguments[0]));
      return 0;
    case 24:
      api.setDefaultCameraRotation(detail::readQuat(guest, arguments[0]));
      return 0;
    case 25:
      return detail::writeResult(guest, api.moveRelative(
          detail::readVec3(guest, arguments[0]),
          detail::readQuat(guest, arguments[1]),
          detail::readFloat(arguments[2])), arguments[5]);
    case 26:
      return detail::writeResult(guest, api.moveRelativeVec(
          detail::readVec3(guest, arguments[0]),
          detail::readQuat(guest, arguments[1]),
          detail::readVec3(guest, arguments[2])), arguments[5]);
    case 27:
      return detail::writeResult(guest, api.orientationFromPos(
          detail::readVec3(guest, arguments[0]),
          detail::readVec3(guest, arguments[1])), arguments[5]);
    case 28:
      return detail::writeResult(guest, api.setFrontDelta(
          detail::readQuat(guest, arguments[0]),
          detail::readFloat(arguments[1]),
          detail::readFloat(arguments[2]),
          detail::readFloat(arguments[3]),
          detail::readFloat(arguments[4])), arguments[5]);
    case 29:
      return detail::writeResult(guest, api.positionToNdi(
          detail::readVec3(guest, arguments[0]),
          detail::readInt32(arguments[1])), arguments[5]);
    case 30:
      api.setUpdateDynamicBodiesPositionsBasedOnParent(detail::readBool(arguments[0]));
      return 0;
    case 31:
      api.stopAnimation(detail::readInt32(arguments[0]));
      return 0;
    case 32:
      api.setAnimationPose(detail::readInt32(arguments[0]),
          detail::readString(guest, arguments[1]),
          detail::readFloat(arguments[2]));
      return 0;
    case 33:
      api.clearAnimationPose(detail::readInt32(arguments[0]));
      return 0;
    case 34:
      return detail::writeResult(guest, api.animationLength(
          detail::readInt32(arguments[0]),
          detail::readString(guest, arguments[1])), arguments[5]);
    case 35:
      api.stopClipById(detail::readInt32(arguments[0]));
      return 0;
    case 36:
      return detail::writeResult(guest, api.timeSeconds(detail::readBool(arguments[0])), arguments[5]);
    case 37:
      return detail::writeResult(guest, api.timeElapsed(), arguments[5]);
    case 38:
      return detail::writeResult(guest, api.currentFrame(), arguments[5]);
    case 39:
      api.setParticleState(detail::readInt32(arguments[0]), detail::readBool(arguments[1]));
      return 0;
    case 40:
      api.createFixedConstraint(detail::readInt32(arguments[0]), detail::readInt32(arguments[1]));
      return 0;
    case 41:
      api.createPointConstraint(detail::readInt32(arguments[0]), detail::readInt32(arguments[1]));
      return 0;
    case 42:
      api.createHingeConstraint(detail::readInt32(arguments[0]), detail::readInt32(arguments[1]));
      return 0;
    case 43:
      return detail::writeResult(guest, api.physicsLayer(detail::readInt32(arguments[0])), arguments[5]);
    case 44:
      return detail::writeResult(guest, api.prefabId(detail::readInt32(arguments[0])), arguments[5]);
    case 45:
      api.setGlobalLight(detail::readInt32(arguments[0]));
      return 0;
    case 46:
      api.applyVertexLighting();
      return 0;
    case 47:
      api.freeLine(detail::readInt32(arguments[0]));
      return 0;
    case 48:
      api.bindTexture(detail::readUInt32(arguments[0]),
          detail::readUInt32(arguments[1]),
          detail::readUInt32(arguments[2]));
      return 0;
    case 49:
      api.unbindTexture(detail::readUInt32(arguments[0]),
          detail::readUInt32(arguments[1]));
      return 0;
    case 50:
      api.unloadShader(detail::readUInt32(arguments[0]));
      return 0;
    case 51:
      api.click(detail::readInt32(arguments[0]), detail::readInt32(arguments[1]));
      return 0;
    case 52:
      api.moveMouse(detail::readVec2(guest, arguments[0]));
      return 0;
    case 53:
      api.setSoundPitch(detail::readInt32(arguments[0]),
          detail::readOptionalFloat(guest, arguments[1]));
      return 0;
    case 54:
      api.setSoundVolume(detail::readInt32(arguments[0]),
          detail::readOptionalFloat(guest, arguments[1]));
      return 0;
    case 55:
      return detail::writeResult(guest, api.getClipByName(
          detail::readString(guest, arguments[0]),
          detail::readInt32(arguments[1])), arguments[5]);
    case 56:
      api.playClipById(detail::readInt32(arguments[0]),
          detail::readOptionalFloat(guest, arguments[1]));
      return 0;
    case 57:
      api.stopClip(detail::readString(guest, arguments[0]),
          detail::readInt32(arguments[1]));
      return 0;
    case 58:
      api.playClip(detail::readString(guest, arguments[0]),
          detail::readInt32(arguments[1]),
          detail::readOptionalFloat(guest, arguments[2]));
      return 0;
    case 59:
      return detail::writeResult(guest, api.getActiveCamera(
          detail::readOptionalInt(guest, arguments[0])), arguments[5]);
    case 60:
      api.setActiveCamera(detail::readOptionalInt(guest, arguments[0]),
          detail::readOptionalInt(guest, arguments[1]));
      return 0;
    case 61:
      return detail::writeResult(guest, api.getMainOctreeId(), arguments[5]);
    case 62:
      api.setVoxelLighting(detail::readInt32(arguments[0]),
          detail::readVec3(guest, arguments[1]));
      return 0;
    case 63:
      return detail::writeResult(guest, api.sceneIdByName(
          detail::readString(guest, arguments[0])), arguments[5]);
    case 64:
      return detail::writeResult(guest, api.sceneNameById(
          detail::readInt32(arguments[0])), arguments[5]);
    case 65:
      return detail::writeResult(guest, api.getGameObjNameForId(
          detail::readInt32(arguments[0])), arguments[5]);
    case 66:
      return detail::writeResult(guest, api.shaderByName(
          detail::readString(guest, arguments[0])), arguments[5]);
    case 67: {
      auto textureName = detail::readString(guest, arguments[0]);
      return detail::writeResult(guest, api.getTextureSamplerId(textureName), arguments[5]);
    }
    case 68: {
      auto textureName = detail::readString(guest, arguments[0]);
      return detail::writeResult(guest, api.getTextureSize(textureName), arguments[5]);
    }
    case 69:
      api.moveCameraTo(detail::readInt32(arguments[0]),
          detail::readVec3(guest, arguments[1]),
          detail::readOptionalFloat(guest, arguments[2]));
      return 0;
    case 70:
      api.sendNotifyMessage("alert", std::any(detail::readString(guest, arguments[0])));
      return 0;
    case 71:
      api.drawText(detail::readString(guest, arguments[0]),
                   detail::readFloat(arguments[1]),
                   detail::readFloat(arguments[2]),
                   detail::readUInt32(arguments[3]),
                   false, std::nullopt, std::nullopt, true, std::nullopt,
                   std::nullopt, std::nullopt, std::nullopt);
      return 0;
    case 72:
      api.renameGameObject(detail::readInt32(arguments[0]),
          detail::readString(guest, arguments[1]));
      return 0;
    case 73: {
      const auto scene = detail::readInt32(arguments[0]);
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
      GameobjAttributes attributes{};
      const auto count = static_cast<std::size_t>(arguments[3]);
      const auto address = arguments[2];
      if (count && (!address || address > std::numeric_limits<std::size_t>::max() - count * 32)) {
        throw std::runtime_error("invalid object attribute pointer");
      }
      for (std::size_t i = 0; i < count; ++i) {
        auto attribute = detail::readAttribute(guest, address + i * 32);
        if (!attributes.attr.emplace(std::move(attribute)).second) {
          throw std::runtime_error("duplicate object attribute field");
        }
      }
      std::unordered_map<std::string, GameobjAttributes> submodels;
      return detail::writeResult(guest, api.makeObjectAttr(scene, std::move(name),
                                                           attributes, submodels), 0);
    }
    case 74: {
      auto attribute = detail::readAttribute(guest, arguments[1]);
      api.setSingleGameObjectAttr(detail::readInt32(arguments[0]),
                                  attribute.first.c_str(), std::move(attribute.second));
      return 0;
    }
    case 75: {
      const auto hits = api.raycast(
          detail::readVec3(guest, arguments[0]),
          detail::readQuat(guest, arguments[1]),
          detail::readFloat(arguments[2]),
          detail::readOptionalInt(guest, arguments[3]));
      const auto capacity = detail::readUInt32(arguments[5]);
      const auto count = std::min(hits.size(), static_cast<std::size_t>(capacity));
      constexpr std::size_t hitSize = 36;
      if (count) {
        if (count > std::numeric_limits<std::size_t>::max() / hitSize) {
          throw std::runtime_error("raycast result is too large");
        }
        std::vector<std::uint8_t> bytes(count * hitSize);
        for (std::size_t i = 0; i < count; ++i) {
          auto* hit = bytes.data() + i * hitSize;
          detail::store32(hit, static_cast<std::uint32_t>(hits[i].id));
          detail::store32(hit + 4, static_cast<std::uint32_t>(hits[i].mask));
          detail::store32(hit + 8, detail::floatBits(hits[i].point.x));
          detail::store32(hit + 12, detail::floatBits(hits[i].point.y));
          detail::store32(hit + 16, detail::floatBits(hits[i].point.z));
          detail::store32(hit + 20, detail::floatBits(hits[i].normal.x));
          detail::store32(hit + 24, detail::floatBits(hits[i].normal.y));
          detail::store32(hit + 28, detail::floatBits(hits[i].normal.z));
          detail::store32(hit + 32, detail::floatBits(hits[i].normal.w));
        }
        if (!writeMemory(guest, detail::guestAddress(arguments[4]), bytes.data(),
                         bytes.size())) {
          throw std::runtime_error("invalid engine API raycast result pointer");
        }
      }
      return detail::writeResult(guest, static_cast<unsigned int>(count), 0);
    }
    case 76:
      return detail::writeResult(
          guest,
          api.drawLine(detail::readVec3(guest, arguments[0]),
                       detail::readVec3(guest, arguments[1]), false, -1,
                       detail::readVec4(guest, arguments[2]), std::nullopt,
                       std::nullopt),
          0);
    case 77: {
      auto field = detail::readString(guest, arguments[0]);
      std::optional<AttributeValue> value;
      if (arguments[1]) {
        value = detail::readAttribute(guest, arguments[1]).second;
      }
      const auto objects = api.getObjectsByAttr(
          std::move(field), std::move(value), detail::readOptionalInt(guest, arguments[2]));
      const auto capacity = detail::readUInt32(arguments[4]);
      const auto count = std::min(objects.size(), static_cast<std::size_t>(capacity));
      if (count) {
        std::vector<std::uint8_t> bytes(count * 4);
        for (std::size_t i = 0; i < count; ++i) {
          detail::store32(bytes.data() + i * 4, static_cast<std::uint32_t>(objects[i]));
        }
        if (!writeMemory(guest, detail::guestAddress(arguments[3]), bytes.data(), bytes.size())) {
          throw std::runtime_error("invalid engine API object query result pointer");
        }
      }
      return detail::writeResult(guest, static_cast<unsigned int>(count), 0);
    }
    case 78:
      return detail::writeResult(guest, api.isKeyDown(detail::readInt32(arguments[0])), 0);
    case 79:
      return detail::writeResult(guest, api.isMouseButtonDown(detail::readInt32(arguments[0])), 0);
    case 80: {
      const auto event = detail::readString(guest, arguments[0]);
      if (event.empty()) {
        throw std::runtime_error("cannot wait for an empty event");
      }
      guest.waitingEvents = {event};
      guest.triggeredEvent = std::nullopt;
      guest.suspendRequested = true;
      return 0;
    }
    case 81: {
      const auto eventsAddress = arguments[0];
      const auto eventCount = arguments[1];
      if (!eventsAddress || eventCount == 0 || eventCount > 64) {
        throw std::runtime_error("invalid event wait list");
      }
      guest.waitingEvents.clear();
      guest.waitingEvents.reserve(static_cast<std::size_t>(eventCount));
      for (std::uint64_t i = 0; i < eventCount; ++i) {
        const auto pointerAddress = eventsAddress + i * sizeof(std::uint64_t);
        if (pointerAddress < eventsAddress ||
            pointerAddress > std::numeric_limits<std::size_t>::max() - sizeof(std::uint64_t)) {
          throw std::runtime_error("invalid event wait list pointer");
        }
        const auto eventAddress = detail::read64(guest, pointerAddress);
        const auto event = detail::readString(guest, eventAddress);
        if (event.empty()) {
          throw std::runtime_error("cannot wait for an empty event");
        }
        guest.waitingEvents.push_back(event);
      }
      guest.triggeredEvent = std::nullopt;
      guest.suspendRequested = true;
      return 0;
    }
    case 82:
      return detail::writeResult(guest, guest.triggeredEvent, arguments[5]);
    case 83: {
      const auto seconds = detail::readFloat(arguments[0]);
      const auto realtime = detail::readBool(arguments[1]);
      if (!std::isfinite(seconds) || seconds < 0.f) {
        throw std::runtime_error("invalid script wait duration");
      }
      guest.waitingEvents.clear();
      guest.triggeredEvent = std::nullopt;
      guest.waitingOnRealtime = realtime;
      guest.waitingUntil = (realtime ? guest.realtimeSeconds : guest.gameTimeSeconds) + seconds;
      guest.suspendRequested = true;
      return 0;
    }
    case 84: {
      const auto event = detail::readString(guest, arguments[0]);
      if (event.empty()) {
        throw std::runtime_error("cannot publish an empty event");
      }
      api.sendNotifyMessage(event, std::string{});
      return 0;
    }
    case 85: {
      const auto objectId = detail::readInt32(arguments[0]);
      const auto field = detail::readString(guest, arguments[1]);
      const auto resultAddress = arguments[2];
      if (!resultAddress || resultAddress > std::numeric_limits<std::size_t>::max() - 32) {
        throw std::runtime_error("invalid object attribute result pointer");
      }

      const auto value = api.getObjectAttribute(objectId, field.c_str());
      if (!value) {
        return 0;
      }

      std::uint8_t result[32]{};
      detail::store64(result, arguments[1]);
      std::uint32_t type = 0;
      std::uint64_t stringBuffer = arguments[3];
      std::uint64_t stringCapacity = arguments[4];

      if (const auto* string = std::get_if<std::string>(&*value)) {
        type = 1;
        if (stringCapacity > 4096) {
          throw std::runtime_error("object attribute string buffer exceeds 4096 bytes");
        }
        if (stringCapacity) {
          if (!stringBuffer) {
            throw std::runtime_error("invalid object attribute string buffer");
          }
          const auto count = std::min<std::size_t>(string->size(), stringCapacity - 1);
          std::vector<std::uint8_t> bytes(count + 1);
          std::copy_n(string->data(), count, bytes.data());
          if (!writeMemory(guest, detail::guestAddress(stringBuffer), bytes.data(), bytes.size())) {
            throw std::runtime_error("invalid object attribute string buffer");
          }
        }
        detail::store64(result + 16, stringBuffer);
      } else if (const auto* number = std::get_if<float>(&*value)) {
        type = 2;
        detail::store32(result + 16, detail::floatBits(*number));
      } else if (const auto* boolean = std::get_if<bool>(&*value)) {
        type = 3;
        detail::store32(result + 16, *boolean ? 1 : 0);
      } else if (const auto* vector = std::get_if<glm::vec2>(&*value)) {
        type = 4;
        detail::store32(result + 16, detail::floatBits(vector->x));
        detail::store32(result + 20, detail::floatBits(vector->y));
      } else if (const auto* vector = std::get_if<glm::vec3>(&*value)) {
        type = 5;
        detail::store32(result + 16, detail::floatBits(vector->x));
        detail::store32(result + 20, detail::floatBits(vector->y));
        detail::store32(result + 24, detail::floatBits(vector->z));
      } else if (const auto* vector = std::get_if<glm::vec4>(&*value)) {
        type = 6;
        detail::store32(result + 16, detail::floatBits(vector->x));
        detail::store32(result + 20, detail::floatBits(vector->y));
        detail::store32(result + 24, detail::floatBits(vector->z));
        detail::store32(result + 28, detail::floatBits(vector->w));
      } else {
        throw std::runtime_error("unsupported object attribute type");
      }

      detail::store32(result + 8, type);
      if (!writeMemory(guest, detail::guestAddress(resultAddress), result, sizeof(result))) {
        throw std::runtime_error("invalid object attribute result pointer");
      }
      return 1;
    }
    case 86: {
      const auto event = detail::readString(guest, arguments[0]);
      if (event.empty()) {
        throw std::runtime_error("cannot hibernate on an empty event");
      }
      guest.waitingEvents = {event};
      guest.triggeredEvent = std::nullopt;
      guest.waitingUntil = std::nullopt;
      guest.hibernateRequested = true;
      guest.suspendRequested = true;
      return 0;
    }
    case 87: {
      const auto seconds = detail::readFloat(arguments[0]);
      const auto realtime = detail::readBool(arguments[1]);
      if (!std::isfinite(seconds) || seconds < 0.f) {
        throw std::runtime_error("invalid CVM hibernation duration");
      }
      guest.waitingEvents.clear();
      guest.triggeredEvent = std::nullopt;
      guest.waitingOnRealtime = realtime;
      guest.waitingUntil =
          (realtime ? guest.realtimeSeconds : guest.gameTimeSeconds) + seconds;
      guest.hibernateRequested = true;
      guest.suspendRequested = true;
      return 0;
    }
    case 88: {
      const auto eventsAddress = arguments[0];
      const auto eventCount = arguments[1];
      if (!eventsAddress || eventCount == 0 || eventCount > 64) {
        throw std::runtime_error("invalid event hibernation list");
      }
      guest.waitingEvents.clear();
      guest.waitingEvents.reserve(static_cast<std::size_t>(eventCount));
      for (std::uint64_t i = 0; i < eventCount; ++i) {
        const auto pointerAddress = eventsAddress + i * sizeof(std::uint64_t);
        if (pointerAddress < eventsAddress ||
            pointerAddress > std::numeric_limits<std::size_t>::max() -
                                 sizeof(std::uint64_t)) {
          throw std::runtime_error("invalid event hibernation list pointer");
        }
        const auto eventAddress = detail::read64(guest, pointerAddress);
        const auto event = detail::readString(guest, eventAddress);
        if (event.empty()) {
          throw std::runtime_error("cannot hibernate on an empty event");
        }
        guest.waitingEvents.push_back(event);
      }
      guest.triggeredEvent = std::nullopt;
      guest.waitingUntil = std::nullopt;
      guest.hibernateRequested = true;
      guest.suspendRequested = true;
      return 0;
    }
    default: 
      return additionalVmSysCalls.dispatchVmSyscalls(guest, id, arguments);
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

namespace {

constexpr std::uint64_t snapshotMagic = 0x415743564d534e50;
constexpr std::uint32_t snapshotVersion = 1;
constexpr std::size_t maxSnapshotSize = 512 * 1024 * 1024;

template <typename T>
void writeSnapshotValue(std::ostream& file, const T& value) {
  static_assert(std::is_trivially_copyable_v<T>);
  file.write(reinterpret_cast<const char*>(&value), sizeof(T));
  if (!file) {
    throw std::runtime_error("could not write CVM snapshot");
  }
}

template <typename T>
T readSnapshotValue(std::istream& file) {
  static_assert(std::is_trivially_copyable_v<T>);
  T value;
  file.read(reinterpret_cast<char*>(&value), sizeof(T));
  if (!file) {
    throw std::runtime_error("could not read CVM snapshot");
  }
  return value;
}

void writeSnapshotString(std::ostream& file, const std::string& value) {
  const auto size = static_cast<std::uint64_t>(value.size());
  writeSnapshotValue(file, size);
  file.write(value.data(), static_cast<std::streamsize>(value.size()));
  if (!file) {
    throw std::runtime_error("could not write CVM snapshot");
  }
}

std::string readSnapshotString(std::istream& file) {
  const auto size = readSnapshotValue<std::uint64_t>(file);
  if (size > maxSnapshotSize) {
    throw std::runtime_error("CVM snapshot value is too large");
  }
  std::string value(static_cast<std::size_t>(size), '\0');
  file.read(value.data(), static_cast<std::streamsize>(value.size()));
  if (!file) {
    throw std::runtime_error("could not read CVM snapshot");
  }
  return value;
}

void writeSnapshotBytes(
    std::ostream& file, const std::vector<std::uint8_t>& bytes) {
  writeSnapshotValue(file, static_cast<std::uint64_t>(bytes.size()));
  file.write(
      reinterpret_cast<const char*>(bytes.data()),
      static_cast<std::streamsize>(bytes.size()));
  if (!file) {
    throw std::runtime_error("could not write CVM snapshot");
  }
}

std::vector<std::uint8_t> readSnapshotBytes(std::istream& file) {
  const auto size = readSnapshotValue<std::uint64_t>(file);
  if (size > maxSnapshotSize) {
    throw std::runtime_error("CVM snapshot value is too large");
  }
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
  file.read(
      reinterpret_cast<char*>(bytes.data()),
      static_cast<std::streamsize>(bytes.size()));
  if (!file) {
    throw std::runtime_error("could not read CVM snapshot");
  }
  return bytes;
}

} // namespace

bool saveToFile(const RiscvVm& vm, const std::string& path, std::string& error) {
  try {
    if (!vm.machine) {
      throw std::runtime_error("cannot save CVM without a machine");
    }

    if (vm.isHalted || vm.error) {
      throw std::runtime_error("cannot save halted or faulted CVM");
    }

    std::vector<std::uint8_t> machineState;
    vm.machine->machine->serialize_to(machineState);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
      throw std::runtime_error("could not open CVM snapshot for writing");
    }

    writeSnapshotValue(file, snapshotMagic);
    writeSnapshotValue(file, snapshotVersion);
    writeSnapshotValue(file, vm.scriptId);
    writeSnapshotValue(file, static_cast<std::uint64_t>(vm.memoryLimit));
    writeSnapshotValue(file, static_cast<std::uint64_t>(vm.stackLimit));
    writeSnapshotValue(file, vm.realtimeSeconds);
    writeSnapshotValue(file, vm.gameTimeSeconds);
    writeSnapshotValue(file, static_cast<std::uint8_t>(vm.waitingOnRealtime));
    writeSnapshotValue(file, static_cast<std::uint8_t>(vm.waitingUntil.has_value()));
    if (vm.waitingUntil) {
      writeSnapshotValue(file, *vm.waitingUntil);
    }
    writeSnapshotValue(file, static_cast<std::uint8_t>(vm.triggeredEvent.has_value()));
    if (vm.triggeredEvent) {
      writeSnapshotString(file, *vm.triggeredEvent);
    }
    writeSnapshotValue(file, static_cast<std::uint64_t>(vm.waitingEvents.size()));
    for (const auto& event : vm.waitingEvents) {
      writeSnapshotString(file, event);
    }
    writeSnapshotString(file, vm.machine->binary);
    writeSnapshotBytes(file, machineState);
    return true;
  } catch (const std::exception& exception) {
    error = exception.what();
    return false;
  }
}

std::shared_ptr<RiscvVm> loadFromFile(
    const std::string& path, std::ostream& output, std::string& error) {
  try {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
      throw std::runtime_error("could not open CVM snapshot");
    }
    if (readSnapshotValue<std::uint64_t>(file) != snapshotMagic) {
      throw std::runtime_error("invalid CVM snapshot magic");
    }
    if (readSnapshotValue<std::uint32_t>(file) != snapshotVersion) {
      throw std::runtime_error("unsupported CVM snapshot version");
    }

    const auto scriptId = readSnapshotValue<std::uint64_t>(file);
    const auto memoryLimit = static_cast<std::size_t>(
        readSnapshotValue<std::uint64_t>(file));
    const auto stackLimit = static_cast<std::size_t>(
        readSnapshotValue<std::uint64_t>(file));
    const auto realtimeSeconds = readSnapshotValue<double>(file);
    const auto gameTimeSeconds = readSnapshotValue<double>(file);
    const bool waitingOnRealtime =
        readSnapshotValue<std::uint8_t>(file) != 0;
    std::optional<double> waitingUntil;
    std::optional<std::string> triggeredEvent;

    if (readSnapshotValue<std::uint8_t>(file) != 0) {
      waitingUntil = readSnapshotValue<double>(file);
    }

    if (readSnapshotValue<std::uint8_t>(file) != 0) {
      triggeredEvent = readSnapshotString(file);
    }

    const auto eventCount = readSnapshotValue<std::uint64_t>(file);
    if (eventCount > maxSnapshotSize) {
      throw std::runtime_error("CVM snapshot event list is too large");
    }
    std::vector<std::string> waitingEvents;
    waitingEvents.reserve(static_cast<std::size_t>(eventCount));
    for (std::uint64_t i = 0; i < eventCount; ++i) {
      waitingEvents.push_back(readSnapshotString(file));
    }

    const auto program = readSnapshotString(file);
    const auto machineState = readSnapshotBytes(file);

    scripting::VmLimits limits;
    limits.memoryBytes = memoryLimit;
    limits.maxStackValues = stackLimit;
    auto vm = std::make_shared<RiscvVm>();
    init(*vm, program, output, limits);
    if (vm->machine->machine->deserialize_from(machineState) != 0) {
      throw std::runtime_error("could not restore CVM machine state");
    }
    vm->scriptId = scriptId;
    vm->realtimeSeconds = realtimeSeconds;
    vm->gameTimeSeconds = gameTimeSeconds;
    vm->waitingOnRealtime = waitingOnRealtime;
    vm->waitingUntil = waitingUntil;
    vm->triggeredEvent = triggeredEvent;
    vm->waitingEvents = std::move(waitingEvents);
    vm->suspendRequested = false;
    vm->yieldRequested = false;
    vm->error = std::nullopt;
    return vm;
  } catch (const std::exception& exception) {
    error = exception.what();
    return nullptr;
  }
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
