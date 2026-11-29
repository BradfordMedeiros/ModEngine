#include "../src/cvm/riscv_vm.h"
#include "../src/cvm/engine_api_bindings.h"
#include "../src/cvm/tinycc_compiler.h"
#include "../src/scripting/script_runtime.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <unordered_map>
#include <variant>
#include <unistd.h>

using namespace modengine;

struct TestVec2 { float x, y; };
struct TestVec3 { float x, y, z; };
struct TestVec4 { float x, y, z, w; };
struct TestQuat { float x, y, z, w; };
struct TestHint { const char* hint; };
struct TestShapeOptions {};
struct TestDelete {};
using TestAttribute = std::variant<TestVec2, TestVec3, TestVec4, std::string,
                                   std::vector<std::string>, float, bool, TestDelete>;
struct TestAttributes { std::unordered_map<std::string, TestAttribute> attr; };
#define TEST_TYPE_VOID void
#define TEST_TYPE_I32 int
#define TEST_TYPE_U32 unsigned int
#define TEST_TYPE_BOOL bool
#define TEST_TYPE_FLOAT float
#define TEST_TYPE_DOUBLE double
#define TEST_TYPE_STRING std::string
#define TEST_TYPE_HINT TestHint
#define TEST_TYPE_VEC2 TestVec2
#define TEST_TYPE_VEC3 TestVec3
#define TEST_TYPE_QUAT TestQuat
#define TEST_TYPE_OPT_I32 std::optional<int>
#define TEST_TYPE_OPT_U32 std::optional<unsigned int>
#define TEST_TYPE_OPT_FLOAT std::optional<float>
#define TEST_TYPE_OPT_STRING std::optional<std::string>
struct TestApi {
  std::vector<int> (*listScenes)(std::optional<std::vector<std::string>>) = nullptr;
  std::optional<int> (*makeObjectAttr)(int, std::string, TestAttributes&,
                                       std::unordered_map<std::string, TestAttributes>&) = nullptr;
  void (*setSingleGameObjectAttr)(int, const char*, TestAttribute) = nullptr;
  void (*sendNotifyMessage)(std::string, std::any) = nullptr;
  void (*drawText)(std::string, float, float, unsigned int, bool,
                   std::optional<TestVec4>, std::optional<unsigned int>, bool,
                   std::optional<std::string>, std::optional<int>, std::optional<float>,
                   std::optional<TestShapeOptions>) = nullptr;
#define MOD_BIND0(ID, NAME, RET) TEST_TYPE_##RET (*NAME)();
#define MOD_BIND1(ID, NAME, RET, A) TEST_TYPE_##RET (*NAME)(TEST_TYPE_##A);
#define MOD_BIND2(ID, NAME, RET, A, B) TEST_TYPE_##RET (*NAME)(TEST_TYPE_##A, TEST_TYPE_##B);
#define MOD_BIND3(ID, NAME, RET, A, B, C) TEST_TYPE_##RET (*NAME)(TEST_TYPE_##A, TEST_TYPE_##B, TEST_TYPE_##C);
#define MOD_BIND4(ID, NAME, RET, A, B, C, D) TEST_TYPE_##RET (*NAME)(TEST_TYPE_##A, TEST_TYPE_##B, TEST_TYPE_##C, TEST_TYPE_##D);
#define MOD_BIND5(ID, NAME, RET, A, B, C, D, E) TEST_TYPE_##RET (*NAME)(TEST_TYPE_##A, TEST_TYPE_##B, TEST_TYPE_##C, TEST_TYPE_##D, TEST_TYPE_##E);
#include "../tools/cvm/include/modengine_api.def"
#undef MOD_BIND0
#undef MOD_BIND1
#undef MOD_BIND2
#undef MOD_BIND3
#undef MOD_BIND4
#undef MOD_BIND5
};

static int rootScene() { return 73; }
static bool objectExists(int id) { return id == 12; }
static std::optional<int> findObject(std::string name, int scene) {
  if (name == "player" && scene == 73) return -12;
  return std::nullopt;
}
static TestVec3 objectPosition(int id, bool world, std::string hint) {
  assert(id == 12 && world && hint == "world");
  return {1.5f, -2.0f, 3.25f};
}
static bool positionWasSet = false;
static const char* savedHint = nullptr;
static void setPosition(int id, TestVec3 position, bool world, TestHint hint) {
  assert(id == 12 && position.x == -1.5f && position.y == 2 && position.z == 4);
  assert(!world);
  if (hint.hint) {
    assert(std::string(hint.hint) == "C script");
    savedHint = hint.hint;
  }
  positionWasSet = true;
}
static std::optional<float> animationLength(int id, std::string name) {
  if (id == 12 && name == "walk") return -2.5f;
  return std::nullopt;
}
static float soundVolume = 0;
static void setVolume(int id, std::optional<float> volume) {
  assert(id == 12);
  soundVolume = volume.value_or(-100);
}
static double timeElapsed() { return -123.25; }
static TestQuat frontDelta(TestQuat q, float a, float b, float c, float d) {
  assert(q.x == 1 && q.y == 2 && q.z == 3 && q.w == 4);
  assert(a == 5 && b == 6 && c == 7 && d == 8);
  return {9, 10, 11, 12};
}
static std::optional<std::string> objectName(int id) {
  if (id == 12) return "player";
  return std::nullopt;
}
static int createdObjects = 0;
static int updatedAttributes = 0;
static bool renamed = false;
static std::vector<int> listScenes(std::optional<std::vector<std::string>> tags) {
  assert(!tags);
  return {73};
}
static std::optional<int> createObject(int scene, std::string name, TestAttributes& attrs,
                                       std::unordered_map<std::string, TestAttributes>& submodels) {
  assert((scene == 73 || scene == 0) && submodels.empty());
  if (name == "duplicate") return std::nullopt;
  if (name == "cvm-crate") {
    assert(attrs.attr.size() == 3);
    assert(std::get<std::string>(attrs.attr.at("mesh")) == "./res/models/box/crate.gltf");
    const auto position = std::get<TestVec3>(attrs.attr.at("position"));
    assert(position.x == 0 && position.y == 2 && position.z == -3);
    ++createdObjects;
    return 12;
  }
  assert(name == "cube" && attrs.attr.size() == 6);
  assert(std::get<std::string>(attrs.attr.at("mesh")) == "box");
  if (std::get<float>(attrs.attr.at("mass")) != 2.5f)
    std::cerr << "unexpected object mass: " << std::get<float>(attrs.attr.at("mass")) << '\n';
  assert(std::get<float>(attrs.attr.at("mass")) == 2.5f);
  assert(std::get<bool>(attrs.attr.at("enabled")));
  const auto uv = std::get<TestVec2>(attrs.attr.at("uv"));
  const auto pos = std::get<TestVec3>(attrs.attr.at("position"));
  const auto tint = std::get<TestVec4>(attrs.attr.at("tint"));
  assert(uv.x == 1 && uv.y == 2);
  assert(pos.x == 3 && pos.y == 4 && pos.z == 5);
  assert(tint.x == 6 && tint.y == 7 && tint.z == 8 && tint.w == 9);
  ++createdObjects;
  return 12;
}
static void setAttribute(int id, const char* field, TestAttribute value) {
  assert(id == 12);
  if (std::string(field) == "tint") {
    const auto tint = std::get<TestVec4>(value);
    assert(tint.x == 0.2f && tint.y == 0.8f && tint.z == 1 && tint.w == 1);
  } else {
    assert(std::string(field) == "mass" && std::get<float>(value) == -3.5f);
  }
  ++updatedAttributes;
}
static void renameObject(int id, std::string name) {
  assert(id == 12 && name == "renamed");
  renamed = true;
}

struct DestroyOnOutput : std::streambuf {
  scripting::ScriptRuntime* runtime = nullptr;
  scripting::ScriptId id = 0;
  int count = 0;

  int_type overflow(int_type ch) override {
    ++count;
    runtime->destroy(id);
    return ch;
  }
};

std::string compile(const std::string& source) {
  std::string error;
  const auto program = cvm::tinycc::compile(source, error);
  if (!program) {
    std::cerr << error << '\n';
    std::abort();
  }
  return *program;
}

int main() {
  const auto program = compile(R"(
    extern void modprint(const char *, ...);
    struct Point { int x; int y; };
    int total(struct Point *p) { return p->x + p->y; }
    int main(void) {
      struct Point values[2] = {{3, 5}, {7, 9}};
      struct Point *p = values + 1;
      modprint("%s %d %c %%\n", "value", total(p), 65);
      return total(p);
    }
  )");

  std::ostringstream output;
  scripting::ScriptRuntime runtime;
  runtime.setFuelPerTick(1);
  auto vm = std::make_shared<cvm::RiscvVm>(program, output);
  const auto id = runtime.create(vm);
  for (int i = 0; i < 100000 && !vm->halted() && !vm->faulted(); ++i) {
    const auto ticks = runtime.tick();
    assert(ticks.size() == 1 && ticks[0].instructionsExecuted <= 1);
  }
  if (vm->faulted()) std::cerr << *vm->fault() << '\n';
  assert(vm->halted() && output.str() == "value 16 A %\n");
  assert(vm->stack().back() == 16);
  assert(runtime.get(id) == vm.get());

  std::string error;
  const auto example = cvm::tinycc::compileSourceFile(EXAMPLE_DIR "/pointers.c", error);
  assert(example);
  std::ostringstream exampleOutput;
  cvm::RiscvVm exampleVm(*example, exampleOutput);
  while (!exampleVm.halted() && !exampleVm.faulted()) exampleVm.run(100);
  assert(exampleVm.halted());
  assert(exampleOutput.str() == "position: 15, 20 (sum: 35)\n");

  for (const auto& test : {
      std::pair<const char*, const char*>{EXAMPLE_DIR "/count.c", "0\n1\n2\n"},
      {EXAMPLE_DIR "/struct.c", "position: 15, 20\n"},
  }) {
    const auto existing = cvm::tinycc::compileSourceFile(test.first, error);
    assert(existing);
    std::ostringstream existingOutput;
    cvm::RiscvVm existingVm(*existing, existingOutput);
    for (int i = 0; i < 1000 && !existingVm.halted() && !existingVm.faulted(); ++i)
      existingVm.run(100);
    assert(existingVm.halted() && existingOutput.str() == test.second);
  }

  char path[] = "/tmp/modengine-vm-test-XXXXXX";
  const int file = mkstemp(path);
  assert(file >= 0);
  close(file);
  assert(cvm::tinycc::compileFile(EXAMPLE_DIR "/pointers.c", path, error));
  std::ifstream saved(path, std::ios::binary);
  const std::string loaded(std::istreambuf_iterator<char>(saved), {});
  saved.close();
  std::remove(path);
  std::ostringstream savedOutput;
  cvm::RiscvVm savedVm(loaded, savedOutput);
  while (!savedVm.halted() && !savedVm.faulted()) savedVm.run(100);
  assert(savedVm.halted() && savedOutput.str() == exampleOutput.str());

  const auto functions = compile(R"(
    int total(int n) { return n ? n + total(n - 1) : 0; }
    int (*function)(int) = total;
    int main(void) { return function(5); }
  )");
  cvm::RiscvVm functionVm(functions, output);
  for (int i = 0; i < 100 && !functionVm.halted() && !functionVm.faulted(); ++i)
    functionVm.run(100);
  if (functionVm.faulted()) std::cerr << "function VM: " << *functionVm.fault() << '\n';
  assert(functionVm.halted() && functionVm.stack().back() == 15);

  assert(!cvm::tinycc::compile("int main(void) { return missing_symbol(); }", error));
  assert(!error.empty());

  const auto infinite = compile("int main(void) { for (;;) {} }");
  auto loop = std::make_shared<cvm::RiscvVm>(infinite, output);
  const auto loopId = runtime.create(loop);
  runtime.setFuelPerTick(3);
  auto ticks = runtime.tick();
  assert(ticks.size() == 1 && ticks[0].result == scripting::RunResult::OutOfFuel);
  assert(ticks[0].instructionsExecuted == 3);
  assert(runtime.suspend(loopId));
  assert(runtime.tick()[0].result == scripting::RunResult::Suspended);
  const auto count = loop->instructionsExecuted();
  assert(runtime.tick().empty() && loop->instructionsExecuted() == count);
  assert(runtime.resume(loopId));
  assert(runtime.tick()[0].instructionsExecuted == 3);
  assert(runtime.destroy(loopId) && runtime.tick().empty());

  const auto outOfMemory = compile(R"(
    int main(void) {
      volatile char *p = (volatile char *)0x10000000;
      for (;;) { *p = 1; p += 4096; }
    }
  )");
  auto limited = std::make_shared<cvm::RiscvVm>(outOfMemory, output,
      scripting::VmLimits{65536, 1024, 1024});
  runtime.create(limited);
  runtime.setFuelPerTick(100);
  for (int i = 0; i < 100 && !limited->faulted(); ++i) runtime.tick();
  assert(limited->faulted() && limited->fault()->find("Out of memory") != std::string::npos);

  const auto syscall = compile(R"(
    int main(void) { __asm__ volatile ("li a7, 64\necall"); return 0; }
  )");
  cvm::RiscvVm denied(syscall, output);
  for (int i = 0; i < 100 && !denied.faulted(); ++i) denied.run(10);
  assert(denied.faulted() && denied.fault()->find("unknown guest host call") != std::string::npos);

  const auto invalidFormat = compile(R"(
    extern void modprint(const char *, ...);
    int main(void) { modprint("%f", 1.0); return 0; }
  )");
  cvm::RiscvVm invalidFormatVm(invalidFormat, output);
  for (int i = 0; i < 100 && !invalidFormatVm.faulted(); ++i) invalidFormatVm.run(100);
  assert(invalidFormatVm.faulted() &&
         invalidFormatVm.fault()->find("unsupported modprint format") != std::string::npos);

  DestroyOnOutput buffer;
  buffer.runtime = &runtime;
  std::ostream abortingOutput(&buffer);
  const auto printing = compile(R"(
    extern void modprint(const char *, ...);
    int main(void) { for (;;) modprint("hello"); }
  )");
  auto toDestroy = std::make_shared<cvm::RiscvVm>(printing, abortingOutput);
  buffer.id = runtime.create(toDestroy);
  runtime.setFuelPerTick(1000);
  for (int i = 0; i < 100 && buffer.count == 0; ++i) runtime.tick();
  assert(buffer.count == 1 && runtime.get(buffer.id) == nullptr);
  assert(toDestroy->suspended());

  TestApi api{};
  api.rootSceneId = rootScene;
  api.gameobjExists = objectExists;
  api.getGameObjectByName = findObject;
  api.getGameObjectPos = objectPosition;
  api.setGameObjectPosition = setPosition;
  api.animationLength = animationLength;
  api.setSoundVolume = setVolume;
  api.timeElapsed = timeElapsed;
  api.setFrontDelta = frontDelta;
  api.getGameObjNameForId = objectName;
  api.listScenes = listScenes;
  api.makeObjectAttr = createObject;
  api.setSingleGameObjectAttr = setAttribute;
  api.renameGameObject = renameObject;
  const auto apiProgram = compile(R"(
    #include <modengine.h>
    int main(void) {
      if (mod_rootSceneId() != 73 || !mod_gameobjExists(12) || mod_gameobjExists(8)) return 1;
      mod_optional_int found = mod_getGameObjectByName("player", 73);
      if (!found.present || found.value != -12) return 2;
      found = mod_getGameObjectByName("missing", 73);
      if (found.present) return 3;
      mod_vec3 p;
      mod_getGameObjectPos(&p, 12, 1, "world");
      if (p.x != 1.5f) return 41;
      if (p.y != -2) return 42;
      if (p.z != 3.25f) return 43;
      mod_vec3 new_position = {-1.5f, 2, 4};
      mod_setGameObjectPosition(12, &new_position, 0, 0);
      mod_setGameObjectPosition(12, &new_position, 0, "temporary guest hint");
      mod_optional_float length = mod_animationLength(12, "walk");
      if (!length.present || length.value != -2.5f) return 5;
      length = mod_animationLength(12, "other");
      if (length.present) return 6;
      char name[4];
      int n = mod_getGameObjNameForId(name, sizeof(name), 12);
      if (n != 6) return 81;
      if (name[0] != 'p') return 83;
      if (name[2] != 'a') return 84;
      if (name[3] != 0) return 85;
      n = mod_getGameObjNameForId(0, 0, 12);
      if (n != 6) return 9;
      n = mod_getGameObjNameForId(name, sizeof(name), 13);
      if (n != -1) return 10;
      float volume = 0.75f;
      mod_setSoundVolume(12, &volume);
      if (mod_timeElapsed() != -123.25) return 7;
      mod_quat q;
      mod_quat input = {1, 2, 3, 4};
      mod_setFrontDelta(&q, &input, 5, 6, 7, 8);
      if (q.x != 9 || q.y != 10 || q.z != 11 || q.w != 12) return 11;
      return 0;
    }
  )");
  cvm::RiscvVm apiVm(apiProgram, output);
  cvm::bindEngineApi(apiVm, api);
  for (int i = 0; i < 1000 && !apiVm.halted() && !apiVm.faulted(); ++i) apiVm.run(100);
  if (apiVm.faulted()) std::cerr << "API VM: " << *apiVm.fault() << '\n';
  if (apiVm.halted() && apiVm.stack().back() != 0)
    std::cerr << "API VM exit: " << apiVm.stack().back() << '\n';
  assert(apiVm.halted() && apiVm.stack().back() == 0 && positionWasSet && soundVolume == 0.75f);
  assert(savedHint && std::string(savedHint) == "C script");

  const auto objectProgram = compile(R"(
    #include <modengine.h>
    int main(void) {
      mod_vec2 uv = {1, 2};
      mod_vec3 pos = {3, 4, 5};
      mod_vec4 tint = {6, 7, 8, 9};
      mod_attribute attrs[6];
      mod_attr_string(&attrs[0], "mesh", "box");
      mod_attr_float(&attrs[1], "mass", 2.5f);
      mod_attr_bool(&attrs[2], "enabled", 1);
      mod_attr_vec2(&attrs[3], "uv", &uv);
      mod_attr_vec3(&attrs[4], "position", &pos);
      mod_attr_vec4(&attrs[5], "tint", &tint);
      mod_optional_int object = mod_makeObject(73, "cube", attrs, 6);
      if (!object.present || object.value != 12) return 1;
      mod_attribute mass;
      mod_attr_float(&mass, "mass", -3.5f);
      mod_setObjectAttr(object.value, &mass);
      mod_renameGameObject(object.value, "renamed");
      if (mod_makeObject(73, "duplicate", 0, 0).present) return 2;
      return 0;
    }
  )");
  cvm::RiscvVm objectVm(objectProgram, output);
  cvm::bindEngineApi(objectVm, api);
  for (int i = 0; i < 1000 && !objectVm.halted() && !objectVm.faulted(); ++i) objectVm.run(100);
  if (objectVm.faulted()) std::cerr << "object API VM: " << *objectVm.fault() << '\n';
  assert(objectVm.halted() && objectVm.stack().back() == 0);
  assert(createdObjects == 1 && updatedAttributes == 1 && renamed);

  TestApi rootApi = api;
  rootApi.rootSceneId = []() { return 0; };
  cvm::RiscvVm rootObject(compile(R"(
    #include <modengine.h>
    int main(void) { return mod_makeObject(mod_rootSceneId(), "duplicate", 0, 0).present; }
  )"), output);
  cvm::bindEngineApi(rootObject, rootApi);
  for (int i = 0; i < 1000 && !rootObject.halted() && !rootObject.faulted(); ++i) rootObject.run(100);
  assert(rootObject.halted() && rootObject.stack().back() == 0);

  for (const auto& test : {
      std::pair<const char*, const char*>{
          "mod_makeObject(999, \"cube\", 0, 0);", "engine API scene does not exist"},
      {"mod_makeObject(73, \"cube\", (mod_attribute*)1, 1);", "invalid object attribute pointer"},
      {"mod_makeObject(73, \"cube\", 0, 65);", "too many object attributes"},
      {"mod_attribute a[2]; mod_attr_float(&a[0], \"x\", 1); mod_attr_float(&a[1], \"x\", 2); "
       "mod_makeObject(73, \"cube\", a, 2);", "duplicate object attribute field"},
      {"mod_attribute a; mod_attr_float(&a, \"x\", 1); a.type = 99; "
       "mod_setObjectAttr(12, &a);", "invalid object attribute type"},
      {"mod_attribute a; mod_attr_bool(&a, \"x\", 1); a.value.boolean = 2; "
       "mod_setObjectAttr(12, &a);", "invalid engine API boolean"},
      {"mod_attribute a; mod_attr_string(&a, \"x\", (const char*)1); "
       "mod_setObjectAttr(12, &a);", "invalid engine API string"},
      {"mod_attribute a; mod_attr_float(&a, \"x\", 1); "
       "mod_setObjectAttr(999, &a);", "engine API object does not exist"},
  }) {
    cvm::RiscvVm invalid(compile(std::string("#include <modengine.h>\nint main(void) { ") +
                                test.first + " return 0; }"), output);
    cvm::bindEngineApi(invalid, api);
    for (int i = 0; i < 1000 && !invalid.halted() && !invalid.faulted(); ++i) invalid.run(100);
    if (invalid.faulted() && *invalid.fault() != test.second)
      std::cerr << "unexpected object API fault: " << *invalid.fault() << '\n';
    assert(invalid.faulted() && *invalid.fault() == test.second);
  }
  assert(createdObjects == 1 && updatedAttributes == 1);

  const auto objectExample = cvm::tinycc::compileSourceFile(EXAMPLE_DIR "/object_creation.c", error);
  assert(objectExample);
  std::ostringstream objectExampleOutput;
  cvm::RiscvVm objectExampleVm(*objectExample, objectExampleOutput);
  cvm::bindEngineApi(objectExampleVm, api);
  for (int i = 0; i < 1000 && !objectExampleVm.halted() && !objectExampleVm.faulted(); ++i)
    objectExampleVm.run(100);
  if (objectExampleVm.faulted()) std::cerr << "object example: " << *objectExampleVm.fault() << '\n';
  assert(objectExampleVm.halted() && objectExampleOutput.str() == "Created cvm-crate: 12\n");
  assert(createdObjects == 2 && updatedAttributes == 2);

  const auto apiExample = cvm::tinycc::compileSourceFile(EXAMPLE_DIR "/engine_api.c", error);
  assert(apiExample);
  std::ostringstream apiExampleOutput;
  cvm::RiscvVm apiExampleVm(*apiExample, apiExampleOutput);
  cvm::bindEngineApi(apiExampleVm, api);
  for (int i = 0; i < 100 && !apiExampleVm.halted() && !apiExampleVm.faulted(); ++i)
    apiExampleVm.run(100);
  assert(apiExampleVm.halted() && apiExampleOutput.str() == "root scene: 73\n");

  cvm::RiscvVm unbound(apiProgram, output);
  for (int i = 0; i < 100 && !unbound.faulted(); ++i) unbound.run(100);
  assert(unbound.faulted() && *unbound.fault() == "engine API is not bound");

  const auto badCall = compile(R"(
    #include <modengine.h>
    int main(void) {
      unsigned long args[6] = {0};
      mod_api_call(99999, args);
      return 0;
    }
  )");
  cvm::RiscvVm unknown(badCall, output);
  cvm::bindEngineApi(unknown, api);
  for (int i = 0; i < 100 && !unknown.faulted(); ++i) unknown.run(100);
  assert(unknown.faulted() && *unknown.fault() == "unknown engine API function");

  const auto badPointer = compile(R"(
    #include <modengine.h>
    int main(void) { return mod_getGameObjectByName((const char *)1, 73).present; }
  )");
  cvm::RiscvVm invalidPointer(badPointer, output);
  cvm::bindEngineApi(invalidPointer, api);
  for (int i = 0; i < 100 && !invalidPointer.faulted(); ++i) invalidPointer.run(100);
  assert(invalidPointer.faulted());

  const auto badBool = compile(R"(
    #include <modengine.h>
    int main(void) {
      unsigned long args[6] = {2};
      mod_api_call(36, args);
      return 0;
    }
  )");
  cvm::RiscvVm invalidBool(badBool, output);
  cvm::bindEngineApi(invalidBool, api);
  api.timeSeconds = [](bool) { return 0.0; };
  for (int i = 0; i < 100 && !invalidBool.faulted(); ++i) invalidBool.run(100);
  assert(invalidBool.faulted() && *invalidBool.fault() == "invalid engine API boolean");

  const auto invalidObjectProgram = compile(R"(
    #include <modengine.h>
    int main(void) {
      mod_vec3 p;
      mod_getGameObjectPos(&p, 999, 1, "world");
      return 0;
    }
  )");
  cvm::RiscvVm invalidObject(invalidObjectProgram, output);
  cvm::bindEngineApi(invalidObject, api);
  for (int i = 0; i < 100 && !invalidObject.faulted(); ++i) invalidObject.run(100);
  assert(invalidObject.faulted() && *invalidObject.fault() == "engine API object does not exist");

  const auto localScaleProgram = compile(R"(
    #include <modengine.h>
    int main(void) {
      mod_vec3 scale = {1, 1, 1};
      mod_setGameObjectScale(12, &scale, 0);
      return 0;
    }
  )");
  cvm::RiscvVm localScale(localScaleProgram, output);
  cvm::bindEngineApi(localScale, api);
  for (int i = 0; i < 100 && !localScale.faulted(); ++i) localScale.run(100);
  assert(localScale.faulted() &&
         *localScale.fault() == "setting local object scale is not supported");

  const auto isolationProgram = compile(R"(
    #include <modengine.h>
    int main(void) { return mod_rootSceneId(); }
  )");
  TestApi otherApi{};
  otherApi.rootSceneId = []() { return 99; };
  cvm::RiscvVm first(isolationProgram, output);
  cvm::RiscvVm second(isolationProgram, output);
  cvm::bindEngineApi(first, api);
  cvm::bindEngineApi(second, otherApi);
  for (int i = 0; i < 100 && (!first.halted() || !second.halted()); ++i) {
    if (!first.halted() && !first.faulted()) first.run(100);
    if (!second.halted() && !second.faulted()) second.run(100);
  }
  assert(first.halted() && first.stack().back() == 73);
  assert(second.halted() && second.stack().back() == 99);

  const auto yieldingProgram = compile(R"(
    #include <modengine.h>
    int main(void) {
      modprint("a");
      mod_yield();
      modprint("b");
      mod_yield();
      modprint("c");
      return 0;
    }
  )");
  std::ostringstream yieldOutput;
  auto yieldingVm = std::make_shared<cvm::RiscvVm>(yieldingProgram, yieldOutput);
  scripting::ScriptRuntime yieldingRuntime;
  yieldingRuntime.setFuelPerTick(10000);
  const auto yieldingId = yieldingRuntime.create(yieldingVm);
  auto yieldTick = yieldingRuntime.tick();
  assert(yieldTick.size() == 1 && yieldTick[0].result == scripting::RunResult::Yielded);
  assert(yieldTick[0].instructionsExecuted < 10000 && yieldOutput.str() == "a");
  assert(yieldingRuntime.suspend(yieldingId));
  assert(yieldingRuntime.tick()[0].result == scripting::RunResult::Suspended);
  assert(yieldingRuntime.tick().empty() && yieldOutput.str() == "a");
  assert(yieldingRuntime.resume(yieldingId));
  yieldTick = yieldingRuntime.tick();
  assert(yieldTick[0].result == scripting::RunResult::Yielded && yieldOutput.str() == "ab");
  yieldTick = yieldingRuntime.tick();
  assert(yieldTick[0].result == scripting::RunResult::Halted && yieldOutput.str() == "abc");
  return 0;
}
