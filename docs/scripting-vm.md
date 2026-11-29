# Embedded script VM

The engine advances `api.scriptRuntime` once per frame after existing
`onFrame` callbacks. Scripts are created by C++ bindings and remain in the
runtime until `destroy(id)` is called. No scripts run automatically.

For an opt-in example, rebuild the engine and run `./run.sh --test-vm` from
Afterworld. The main loop runs a tiny bytecode program that repeatedly prints
`Hello from the ModEngine VM!`, yielding between iterations so it prints at
most once per frame. Its program and print host call are in
`src/scripting/example_program.h`.

```cpp
#include "scripting/script_runtime.h"
#include "scripting/host_binding.h"

using namespace modengine::scripting;
auto& scripts = *api.scriptRuntime;
scripts.setFuelPerTick(1000);  // Per script, per frame; default 1000.
auto id = scripts.create({
  {Opcode::PushI32, 2}, {Opcode::PushI32, 3},
  {Opcode::CallHost, 1}, {Opcode::Halt},
});
bindHostFunction<std::int32_t, std::int32_t, std::int32_t>(
    *scripts.get(id), 1,
    [](std::int32_t a, std::int32_t b) { return a + b; });
```

For real engine API examples, include `scripting/example_engine_bindings.h`
and call `bindExampleEngineApi(*scripts.get(id), api)` before the script runs.
These bindings are opt-in and capture `api` by reference, so it must outlive
the VM. `ExampleHostCall` defines their numeric IDs:

| Call | Stack arguments (push left-to-right) | Result |
| --- | --- | --- |
| `RootSceneId` | none | scene ID |
| `ObjectExists` | object ID | boolean |
| `FindObject` | name address, byte length, scene ID | found boolean, object ID (zero if absent) |
| `ObjectPosition` | object ID, world-space boolean, destination address | writes x, y, z as three little-endian IEEE 754 float32 values |

Names are byte strings in VM memory (maximum 4096 bytes). IDs are 32-bit engine
handles, not pointers. The position call faults on invalid IDs or memory
ranges. Callers must reserve 12 bytes for the result.

Host arguments are pushed left-to-right, and results are pushed onto the stack.
The typed helper supports `int32_t`, `bool`, and `void` results. Complex types
need explicit encoding in VM memory or host-managed handles. For asynchronous
calls, use `Vm::registerHost`: return `HostResult::Yield`, complete the
operation outside the VM, then call `scripts.resume(id)`.

`suspend(id)` stops at the next instruction boundary; `resume(id)` schedules
execution again. The `Yield` opcode resumes automatically on the next frame.
Inspect `get(id)` for the program counter, stack, memory, and fault message.
VM and runtime APIs must be called on the engine thread.

Fuel limits bytecode execution per script, not total frame time. Host calls are
atomic native code and cannot be interrupted by fuel; keep them bounded. VM
memory and stack limits are per instance, but do not include bytecode, host
allocations, locals, or runtime overhead. This prototype is not a security sandbox.

## TinyCC C programs

The C commands use TinyCC to compile freestanding C to RISC-V, interpreted
by libriscv. CMake downloads pinned TinyCC and libriscv revisions on the first
build; TinyCC is LGPL-licensed and is built as a shared library. libriscv is
BSD-licensed. Distribution must include the applicable license notices and
comply with TinyCC's LGPL requirements.

From Afterworld, compile and run an example after rebuilding:

```sh
./run.sh --compile-c tools/cvm/examples/count.c
./run.sh --vm-program tools/cvm/examples/count.mvm
```

Or compile and run directly, without writing an intermediate file:

```sh
./run.sh --run-c tools/cvm/examples/count.c
./run.sh --run-c tools/cvm/examples/pointers.c --vm-memory 131072 --vm-fuel 500
```

For text output, `tools/cvm/examples/hello.c` uses:

```c
extern void modprint(const char *format, ...);
modprint("Hello! Count: %d\n", count);
```

The engine resolves that program path relative to the ModEngine directory.
Use `--compile-c-output build/count.mvm` to select a different output path.
The example prints `0`, `1`, and `2`. Programs execute in the existing
per-frame scheduler, so loops are suspended when their fuel is exhausted.

`--compile-c` now emits a RISC-V ELF file (still named `.mvm` by default).
`--vm-program` also accepts old `MODVM1` programs. The guest uses TinyCC's
64-bit RISC-V C ABI; pointers, arrays, structs, globals, function pointers and
functions including recursion work. This is freestanding C, not a complete C
library or C++ implementation. Programs must define `int main(void)`. The
runtime currently supplies `memcpy`, `memmove`, `memset`, `engine_print_i32`
and `modprint`; standard library headers and other library functions are not
provided. TinyCC may generate additional helper calls for some C operations;
unresolved helpers fail at link time.

`modprint` accepts dynamic formats and strings with `%%`, `%d`, `%i`, `%c`
and `%s`. Width, precision, floating point and other conversions fault the
guest. Output can be interleaved across VM frames.

`--vm-memory` sets each C guest's memory budget in bytes (default 65536,
minimum 4096, rounded down to 4096-byte pages). `--vm-fuel` sets instructions
per script per frame (default 1000). The interpreter steps one guest instruction
at a time. Memory exhaustion and invalid execution fault the guest. The budget
limits guest pages, not total host memory: program bytes, decoded code, page
tables, compiler allocations and runtime overhead are separate. The initial
stack reservation is half the guest budget, capped at 1 MiB; it is not a
separate enforced stack limit. A smaller budget can prevent a program from loading.

The existing `ScriptRuntime` API can create a `cvm::RiscvVm` with `VmLimits`,
then suspend, resume, inspect and destroy it using its script ID. Its
`readMemory`/`writeMemory` take guest virtual addresses; `memory()` is not
available because RISC-V memory is not contiguous. Existing stack-bytecode host
bindings cannot yet be registered for RISC-V guests. The C engine API below and
print imports are available; no Linux syscall interface is installed.

```cpp
#include "cvm/riscv_vm.h"
#include "cvm/tinycc_compiler.h"

std::string error;
auto binary = modengine::cvm::tinycc::compileSourceFile("script.c", error);
if (binary) {
  modengine::scripting::VmLimits limits;
  limits.memoryBytes = 128 * 1024;
  auto vm = std::make_shared<modengine::cvm::RiscvVm>(*binary, std::cout, limits);
  auto id = scripts.create(vm);
  scripts.suspend(id);
  scripts.resume(id);
  scripts.destroy(id);
}
```

### Typed engine API

TinyCC programs can `#include <modengine.h>` without an external include path.
`--run-c` and RISC-V `--vm-program` scripts are bound to the engine's existing
`CustomApiBindings`. For example:

```c
#include <modengine.h>

int main(void) {
  int scene = mod_rootSceneId();
  mod_optional_int player = mod_getGameObjectByName("player", scene);
  if (player.present && mod_gameobjExists(player.value)) {
    mod_vec3 position;
    mod_getGameObjectPos(&position, player.value, 1, 0);
    modprint("found player: %d\n", player.value);
  }
  return 0;
}
```

See `tools/cvm/examples/engine_api.c`. C function names are `mod_` followed by
the CScript binding name; the complete currently exposed set is listed in
`tools/cvm/include/modengine_api.def`. Scalar types are `int`, `unsigned int`,
`float`, `double`, and `int` for boolean. Pass vector and quaternion inputs by
pointer; vector and quaternion results use an output pointer as the first
argument. Quaternion component order is `x, y, z, w`. Optional scalar inputs
use a pointer to the value or null; optional numeric results have `present` and
`value` fields. String inputs are NUL-terminated and limited to 4095 bytes;
null is allowed only for CScript `const char*` and hint arguments. Hints passed
to transform setters become the static label `"C script"` (or remain null),
because the engine retains hint pointers after the call.

The optional string results `mod_sceneNameById` and
`mod_getGameObjNameForId` take `(char *buffer, unsigned long capacity, ...)`
and return the full byte length, or -1 if absent. A nonzero-capacity buffer is
NUL-terminated and may be truncated; capacity is limited to 4096. Use `(0, 0)`
to query the length. Guest pointers are copied through checked VM memory, not
passed to the engine.

`mod_yield()` ends the current scheduler turn and resumes on the next tick.
It does not permanently suspend the script; the host can still suspend or
destroy it separately. `mod_alert(message)` queues a string alert through the
engine's existing notification system. `mod_drawText(text, left, top, size)`
draws white screen-space text for one frame using normalized coordinates; call
it again each frame to keep the text visible.

This is **not the complete CScript API**: bindings needing collections, complex
structures, callbacks, or other unsupported types are not yet exposed. Direct
file and network operations are deliberately excluded, including scene file
creation/loading, saving, downloads, server connections, and package mounting.
This is an API selection, not an isolation guarantee: other engine operations
and compiled C preprocessing may still indirectly access external resources.

Some object IDs and unsupported local-scale updates are checked before calling
the engine, but validation is not comprehensive. Existing native bindings may
assert, crash, block, allocate host memory, or have side effects for invalid or
unexpected inputs; these failures are not confined to the guest. Host calls run
atomically and are not preempted or charged by instruction fuel. Do not rely on
this interface to safely execute hostile or buggy scripts.

For VMs created from C++, include `cvm/engine_api_bindings.h` and call
`bindEngineApi(*vm, api)` before execution. The referenced API and engine
resources must outlive the VM.

**This is not yet a security boundary for hostile input.** Guest instruction
and page limits do not bound native host-call latency, compilation time or
compiler memory. TinyCC compilation and preprocessing happen in the engine
process and source files can include files accessible to that process. The
interpreter and loader have not been independently audited for untrusted code.

Run the standalone TinyCC and runtime tests from the ModEngine directory:

```sh
cmake -S tests -B build/vm-tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build/vm-tests
ctest --test-dir build/vm-tests --output-on-failure
c++ -std=c++17 -Wall -Wextra -pedantic tests/scripting_runtime_test.cpp -o /tmp/scripting_runtime_test
/tmp/scripting_runtime_test
```
