# micro-jet: Jet for microcontrollers

micro-jet runs Jet rules on devices such as the ESP32 and Cortex-M chips. It
loads the same `.jet.json` text as every other runtime and gives the same
results, with three differences that suit firmware:

- **No malloc.** The app decides where memory comes from: one fixed buffer,
  or a heap or pool of its own ([Memory](#memory)). A rule or an input that
  needs more than it may have fails with `MICROJET_ERR_NO_MEMORY`; nothing is
  written past the end of a buffer.
- **No recursion.** Parsing, checking and evaluating use loops and explicit
  stacks in those buffers, so the call stack stays small (the tests load and
  run a rule nested 95 levels deep in a 32 KB thread stack).
- **A subset of Jet.** Everything except the `json` type, and you can leave
  out more to save flash ([Features](#features)). A rule that needs something
  this build doesn't have fails to load with the problem code `unsupported`,
  so a device never evaluates a rule it can't run the same way as the server.

The core is C99 in one header, `microjet.h`. `microjet.hpp` is a C++17 layer
over it that needs no exceptions, RTTI, virtual functions or heap.

## Install

### Zephyr

Jet is a Zephyr module. List it in your app's `west.yml` and run `west update`:

```yaml
manifest:
  projects:
    - name: jet
      url: https://github.com/hansbinderup/jet
      revision: v0.6.0  # x-release-please-version
      path: modules/lib/jet
```

Turn it on in `prj.conf`, and pick what to build in:

```
CONFIG_JET_MICRO=y
CONFIG_JET_MICRO_PRESET_NUMERIC=y     # or FULL (the default), MINIMAL
```

The module generates `microjet.h` from the checkout when the app builds (with
the Python Zephyr already uses) and builds it as a library, so the app only
includes it:

```c
#include <microjet/microjet.h>      // C
#include <microjet/microjet.hpp>    // C++ (CONFIG_CPP, CONFIG_STD_CPP17 or later)
```

| Kconfig | Default | |
|---|---|---|
| `CONFIG_JET_MICRO` | n | Build micro-jet. Selects a full C library. |
| `CONFIG_JET_MICRO_PRESET_FULL`, `_NUMERIC`, `_MINIMAL` | FULL | Which features are built in ([Features](#features)). |
| `CONFIG_JET_MICRO_DOUBLES`, `_STRINGS`, `_LISTS`, `_DATES`, `_HOST_FUNCTIONS`, `_ALLOCATOR` | from the preset | Turn single features on or off on top of the preset. Doubles select printf with floating point. |
| `CONFIG_JET_MICRO_ERROR_STRINGS` | y | Keep error messages; problem codes and positions stay without them. |
| `CONFIG_JET_MICRO_CHUNK_SIZE`, `_LOAD_SIZE` | 1024, 4096 | How runs and loading take memory from a pool ([A memory pool](#a-memory-pool)). |
| `CONFIG_JET_MICRO_CPP` | y with C++ | The C++ wrapper; selects the full C++ library. |

For many rules, load them from a `k_heap` with an allocator of a few lines
([A memory pool](#a-memory-pool)).

`zephyr/samples/micro-jet` loads rules into a fixed buffer and from a
`k_heap`, and `zephyr/tests/micro-jet` runs with each preset in CI, on
`native_sim` and on a Cortex-M3 without an FPU. The programs on
[the site's micro-jet page](https://hansbinderup.github.io/jet/#micro) are
Zephyr apps too.

### CMake

Each [release](https://github.com/hansbinderup/jet/releases) has a CMake
package, `jet-micro-X.Y.Z.tar.gz`, with one target: `microjet::microjet`.

**FetchContent**:

```cmake
include(FetchContent)
set(JET_VERSION 0.6.0)  # x-release-please-version
FetchContent_Declare(microjet URL https://github.com/hansbinderup/jet/releases/download/v${JET_VERSION}/jet-micro-${JET_VERSION}.tar.gz)
FetchContent_MakeAvailable(microjet)

target_link_libraries(app PRIVATE microjet::microjet)
```

Pass `-DMICROJET_PRESET=NUMERIC` or `MINIMAL` to build in fewer features
([Features](#features)), and `-DMICROJET_ERROR_STRINGS=OFF` to leave the
error messages out. Problem codes and positions stay; the messages go.

**Installed, with find_package**: unpack the tarball, then
`cmake -S jet-micro-X.Y.Z -B build && cmake --install build`, and use
`find_package(microjet REQUIRED)`.

### ESP-IDF, or no CMake package

Download
[`microjet.h`](https://github.com/hansbinderup/jet/releases/latest/download/microjet.h)
(and [`microjet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/microjet.hpp)
for C++) into a component, add one `.c` file that holds the implementation,

```c
#define MICROJET_IMPLEMENTATION
#include "microjet.h"
```

and register it: `idf_component_register(SRCS "microjet.c" INCLUDE_DIRS ".")`.

## Load and evaluate (C++)

```cpp
#include <microjet/microjet.hpp>

static unsigned char buf[4096];        // the program, and room to load and run it

// Load once, when the rule arrives: parses and type-checks it into buf.
auto rules = microjet::parse(rule_text, buf);
if (!rules) {
    char why[200];
    rules.describe(why, sizeof why);   // steps.total, column 12: unknown name 'qty'
    report(why);                       // keep running the rule you have
}

// Evaluate as often as you like, in the part of buf the program leaves free.
microjet::Run run(rules);
run.set("temp", 21.5);
run.set("room", "kitchen");
if (run.eval() == MICROJET_OK) {
    fan = run.get_int("fan").value_or(0);
} else {
    report(run.error());               // division by zero
}
```

`Run` also takes inputs as a JSON object, like every other runtime, and writes
outputs the same way:

```cpp
run.set_json(R"({"temp": 21.5, "room": "kitchen"})");
run.eval();
char out[256];
run.outputs_json(out);                 // {"fan":2}
```

or all at once: `microjet::evaluate(rules, inputs_json, out)`.

Getters return `Result<T>`: check `ok()` or use `value_or()`. Nothing throws.

## Load and evaluate (C)

```c
#include <microjet/microjet.h>

static unsigned char buf[4096];
microjet_program prog;
microjet_problem problem;

if (microjet_load_json(&prog, text, len, buf, sizeof buf, &problem) != MICROJET_OK) {
    char why[200];
    microjet_problem_format(&problem, why, sizeof why);
    report(why);
}

int temp = microjet_input_index(&prog, "temp");   // look indexes up once
int fan = microjet_output_index(&prog, "fan");

microjet_run run;
microjet_begin(&run, &prog);
microjet_set_double(&run, temp, 21.5);
if (microjet_eval(&run) == MICROJET_OK) {
    int64_t level;
    microjet_get_int(&run, fan, &level);
} else {
    report(microjet_run_error(&run));
}
```

Record inputs and outputs can be set and read field by field
(`microjet_input_field`, `microjet_set_field_int`, `microjet_get_field_double`,
...) or as JSON (`microjet_set_inputs_json`, `microjet_get_outputs_json`).

## Using your own JSON library

micro-jet has no JSON dependency. It reads the rule, and inputs given as JSON,
with its own small reader that works on the text in place, and it writes
outputs as text into a buffer you pass. Use whatever JSON library your firmware
already has (ArduinoJson, Zephyr's JSON API, cJSON, ...) next to it, in one of
two ways:

- **As text.** Serialize the inputs with your library and pass the text to
  `microjet_set_inputs_json`; parse the text `microjet_get_outputs_json` writes.
- **Without JSON.** Read the values out of your library's document and pass
  them with the typed setters (`microjet_set_int`, `microjet_set_field_double`,
  ...), and read results with the typed getters. Nothing is serialized.

Host functions get their arguments as JSON text and return JSON text, so the
same applies to them.

## Memory

micro-jet never calls malloc. You choose where its memory comes from, per
program:

| | A fixed buffer | A memory pool |
|---|---|---|
| Fits | one rule, or a few, on a small device | many rules, or rules replaced while the device runs |
| Load with | `microjet::parse(text, buf)`, `microjet_load_json` | `Program<Pool>::parse(text)`, `microjet_load_json_alloc` |
| The program holds | the start of your buffer | exactly its own size from the pool |
| Runs | the rest of the buffer (one at a time), or an arena you pass | chunks from the pool, any number at once |
| Too little memory | `MICROJET_ERR_NO_MEMORY` | `MICROJET_ERR_NO_MEMORY`, also past an optional cap |
| Memory goes back | when you reuse the buffer | when the program or run goes (C++), or `microjet_program_free` and `microjet_end` (C) |

Both give the same results, so you can start with a buffer and move to a pool
when a device keeps more rules.

### A fixed buffer

micro-jet works in one buffer you pass when loading:

```
loading:  [ program →                    ← parser scratch ]
after:    [ program | arena for runs                       ]
```

Loading keeps the program at the start of the buffer and parses and checks
the rule in the rest. When it returns, the scratch space is free again, and
runs (`microjet_begin`, `microjet::Run run(rules)`) use it for their inputs,
outputs, and the lists and strings the rule makes. Evaluating again reuses
the same space.

How big the buffer needs to be depends on the rule and its inputs. Load your
rules on a desktop first: `microjet_program_size` (`Program::size()`) says how
many bytes the program keeps, and `microjet_run_size` (`Program::run_size()`)
the least a run needs before any lists or strings. Loading needs about two and
a half times the program while it works, since it parses and checks one step
at a time. Then leave room for the largest lists and strings you expect. A
buffer that is too small is never a crash: loading or evaluating returns
`MICROJET_ERR_NO_MEMORY`.

For the rules in [`bench/cases`](../../bench/cases) on a 64-bit desktop (a
32-bit microcontroller needs less, since its pointers are half the size):

| Rule | Program | Buffer to load it | Arena to evaluate it |
|---|---:|---:|---:|
| `shipping`: 4 steps | 726 B | 1.8 KB | 0.4 KB |
| `checkout`: 13 steps over 12 cart lines | 1.5 KB | 3.6 KB | 1.2 KB |
| `orders-10k`: 7 steps over 10,000 orders | 1.0 KB | 2.4 KB | 830 KB (625 KB of it the inputs) |

A step that ends in a bool, int or double gives back the lists and strings it
made on the way, and one that ends in a string or a list of numbers keeps only
that. So a run needs room for its inputs, the lists and strings that steps
keep, and the most that one step makes at a time.

A run can live as long as the program and be evaluated again and again.
Setting an input discards the last evaluation's outputs and the space they
used, so a loop of `set` and `eval` with bool, int and double inputs never
grows. String, list and record inputs are copied into the arena, and a new
value doesn't free the one it replaces, so for a run fed those forever, call
`microjet_reset(&run)` (`run.reset()`) before each round of inputs. It
forgets every input and frees their space:

```cpp
microjet::Run run(rules);
for (;;) {
    run.reset();
    run.set("mode", read_mode());       // a string
    run.set("temp", read_temp());
    if (run.eval() == MICROJET_OK) apply(run.get_int("fan").value_or(0));
}
```

The free part of the buffer holds one run at a time. A loaded program is
read-only, so to evaluate it in two tasks at once, give the second run an
arena of its own: `microjet_begin_in(&run, &prog, arena, sizeof arena)`
(`microjet::Run run(rules, arena)`).

### A memory pool

Any heap or pool works: Zephyr's `k_heap`, FreeRTOS's `pvPortMalloc`, TLSF, a
`std::pmr` resource, or plain `malloc`. micro-jet only allocates and frees; it
never reallocates. You write the allocator, which takes a few lines; here it is
over a Zephyr `k_heap`.

In C++, an allocator is any type with `allocate` and `deallocate`, passed as a
template parameter, so there are no virtual functions. One with no state is
made as needed:

```cpp
#include <zephyr/kernel.h>
#include <microjet/microjet.hpp>

K_HEAP_DEFINE(rules_heap, 16 * 1024);

struct RulesHeap {
    void* allocate(std::size_t n) { return k_heap_alloc(&rules_heap, n, K_NO_WAIT); }
    void deallocate(void* p) { k_heap_free(&rules_heap, p); }
};
using Rules = microjet::Program<RulesHeap>;

Rules thermostat = Rules::parse(thermostat_text);
Rules alarms = Rules::parse(alarms_text);

microjet::Run run(thermostat);         // takes chunks from the same heap
run.set("temp", 21.5);
run.eval();
// the run and the programs give their memory back when they go
```

One with state, such as a heap picked at run time, is passed by reference and
must outlive the programs and runs that use it:

```cpp
struct KHeap {
    k_heap* heap;
    void* allocate(std::size_t n) { return k_heap_alloc(heap, n, K_NO_WAIT); }
    void deallocate(void* p) { k_heap_free(heap, p); }
};
KHeap pool{&rules_heap};
auto rules = microjet::Program<KHeap>::parse(text, pool);
```

Don't let the allocator wait (`K_NO_WAIT`, or your heap's equivalent): when
the heap is full, return `nullptr` and micro-jet reports
`MICROJET_ERR_NO_MEMORY`. A `k_heap` is thread-safe, so programs and runs in
several threads can share one.

`Program<Pool>` and `Run` are move-only and free what they hold in their
destructors, so they can live in containers and class members, and swapping in
a rule that just arrived is an assignment: `thermostat = Rules::parse(new_text);`.
A program must not move while runs of it exist. `microjet::Pmr` adapts a
`std::pmr::memory_resource` where the toolchain has one (not on Zephyr).

In C, describe the allocator once, as two functions and the pointer they get;
programs and runs keep a copy:

```c
#include <zephyr/kernel.h>
#include <microjet/microjet.h>

K_HEAP_DEFINE(rules_heap, 16 * 1024);

static void* heap_alloc(void* heap, size_t n) { return k_heap_alloc(heap, n, K_NO_WAIT); }
static void heap_free(void* heap, void* p) { k_heap_free(heap, p); }
static const microjet_allocator pool = {heap_alloc, heap_free, &rules_heap, 0};   // 0: no cap

microjet_program prog;
microjet_load_json_alloc(&prog, text, len, NULL, 0, &pool, &problem);
microjet_run run;
microjet_begin(&run, &prog);           // takes chunks from the program's allocator
...
microjet_end(&run);                    // gives them back
microjet_program_free(&prog);
```

How it uses the pool:

- **Loading** takes a block of `MICROJET_LOAD_SIZE` bytes (4 KB) and doubles
  it until the rule fits, then loads once more into a block of exactly the
  program's size and gives the big one back. A small rule ends up holding
  well under 1 KB.
- **Runs** take chunks of `MICROJET_CHUNK_SIZE` bytes (1 KB) as they need
  them; a list or string bigger than that gets a chunk of its own. Evaluating
  again, `reset()` and destroying the run give chunks back, so a long-lived
  run stays flat.
- **A cap.** `max_bytes` (the last argument of `parse`, or the
  `microjet_allocator` field) limits what one program, and one run, holds at
  a time, so one bad rule or input can't drain the pool. Give a run its own
  cap with `microjet_begin_alloc(&run, &prog, &capped)`.
- **Fixed-size blocks** (`k_mem_slab`) work if `MICROJET_CHUNK_SIZE` matches
  the block size, but a list bigger than one block can't be evaluated.

`MICROJET_ALLOCATOR=0` leaves pool support out (about 1.5 KB of flash); the
`MINIMAL` preset does.

## Host functions

Functions the app provides work as in the other runtimes: a name, a signature
and a callback that gets its arguments as a JSON array and writes its result
as JSON.

```c
static struct sensor_value cpu_temp;   // sensor_channel_get(dev, SENSOR_CHAN_DIE_TEMP, &cpu_temp)

static int reading(void* user, const char* args, size_t args_len, char* result, size_t result_size) {
    // args is ["cpu_temp"]; write the result as JSON. Return nonzero to fail, with result as the message.
    snprintk(result, result_size, "%d.%06d", cpu_temp.val1, cpu_temp.val2);
    return 0;
}

static const microjet_function functions[] = {{"reading", "string -> double", reading, NULL}};
microjet_load_json_with(&prog, text, len, functions, 1, buf, sizeof buf, &problem);
```

A rule calls it like any function, `reading('cpu_temp') > max_temp`, or as a
method on its first argument: `'cpu_temp'.reading()`.


## Errors

| Status | From | Means |
|---|---|---|
| `MICROJET_ERR_LOAD` | loading | The rule is wrong, or `unsupported`. The `microjet_problem` has the code, path, line, column and message, as `validate` gives them in the other runtimes. |
| `MICROJET_ERR_NO_MEMORY` | loading, evaluating | A buffer you passed in is too small, or the pool is out of memory or past its cap. |
| `MICROJET_ERR_RUNTIME` | evaluating | Division by zero, overflow, index out of range, a host function failed. |
| `MICROJET_ERR_INPUT`, `MICROJET_ERR_MISSING_INPUT` | evaluating | These inputs are wrong. The program is fine and can evaluate the next inputs. |
| `MICROJET_ERR_TYPE`, `MICROJET_ERR_INDEX` | setters, getters | The app asked for the wrong type, or an input or output that doesn't exist. |

## Bytecode

A device can load rules that were checked ahead of time, as bytecode, instead
of JSON. It skips the parser and the type checker, so it loads 50 to 150
times faster in less than half the memory, and a build that loads only
bytecode (`MICROJET_LOAD_JSON=0`) takes less than half the flash (see
[Size](#size)). Evaluation is the same either way, and so are the inputs and
outputs: JSON, or the typed setters and getters.

The JSON rule stays the source. Compile it on your server or in your build
with the `jet-cli` command line tool, which checks it with the Rust runtime
and writes the bytecode ([format](../../SPEC.md#10-bytecode-optional)). It
needs Rust and Python 3 to build:

```sh
cargo install --path tools/jet-cli                 # or: cargo install --git https://github.com/hansbinderup/jet jet-cli
jet-cli compile shipping.jet.json                  # writes shipping.jetb
```

or with Nix, without cloning anything:

```sh
nix run github:hansbinderup/jet -- compile shipping.jet.json
nix profile install github:hansbinderup/jet      # puts jet-cli on your PATH
```

or from C or C++ with `microjet_compile` / `microjet::compile`, or from a
server in any Jet runtime:
[Rust](rust.md#compiling-rules-for-micro-jet),
[JavaScript](javascript.md#compiling-rules-for-micro-jet),
[Python](python.md#compiling-rules-for-micro-jet),
[C++](cpp.md#compiling-rules-for-micro-jet) or
[C#](csharp.md#compiling-rules-for-micro-jet), which all write the same bytes. Then load
the bytes on the device:

```c
static unsigned char buf[4096];
microjet_program prog;
microjet_problem problem;
if (microjet_load_bytecode(&prog, bytes, len, buf, sizeof buf, &problem) != MICROJET_OK) { ... }
```

(`microjet::from_bytecode(bytes, len, buf)` in C++.) `microjet_is_bytecode`
tells bytecode from JSON text, and `microjet_load_any` loads whichever it is
given. On Zephyr, `CONFIG_JET_MICRO_LOAD_JSON=n` makes a build that loads only
bytecode. Bytes 12 to 19 hold
`microjet_source_hash` of the rule's JSON text, so you can always find the
rule a file came from.

Bytecode is tied to a micro-jet release: one from another release, or one
that needs a feature this build leaves out, fails to load with the code
`unsupported`, so recompile rules when you update micro-jet.

Every file ends with a CRC-32 of the rest, so bytecode damaged on the way (a
broken download, a bad flash page) fails to load with `invalid_bytecode`.
Loading also checks that every index, slot and jump stays inside the program,
but not the code itself, and a checksum doesn't stop bytes made on purpose or
by a broken compiler. So load bytecode only from a source you trust, as you
would firmware: over TLS from your own server, or signed. A device that takes
bytecode from anywhere else can build with `MICROJET_VERIFY=1`
(`CONFIG_JET_MICRO_VERIFY=y` on Zephyr, `"verify": true` in a target file):
the loader then also checks the type of every value on the stack, every jump
and every loop, so any bytes that load are safe to evaluate, like a JSON rule.
It costs about 5 KB of flash, and loading takes about three times as long.

A rule that calls host functions compiles with their names and signatures
(`jet-cli compile rule.jet.json -f 'matches=string, string -> bool'`, or the
functions passed to `microjet_compile_with`). The device passes its own to
`microjet_load_bytecode_with`, and loading fails with `invalid_function` if
one the rule calls is missing or has another signature.

### A target file

Describe the device once, in `jet.target.json` next to your rules: its
preset and features, the host functions it registers, and the rules to build
for it ([schema](../../tools/jet-cli/target.schema.json)):

```json
{
  "$schema": "https://raw.githubusercontent.com/hansbinderup/jet/main/tools/jet-cli/target.schema.json",
  "preset": "numeric",
  "features": { "error_strings": false },
  "functions": { "read_sensor": "int -> double" },
  "rules": ["rules/*.jet.json"],
  "out": "build/rules"
}
```

Then, in that folder:

```sh
jet-cli validate        # every rule: problems, and whether this device can run it
jet-cli build           # every rule to build/rules/<name>.jetb
jet-cli config-header > jet_config.h        # the device's MICROJET_* flags
jet-cli config-header --kconfig >> prj.conf # or as Zephyr Kconfig
```

A rule that needs a feature the device leaves out fails in `validate` and
`build`, naming the feature, so the device never gets bytecode it would
refuse. Build micro-jet with `-DMICROJET_CONFIG_HEADER='"jet_config.h"'` (or
put the defines before `#include "microjet.h"`), and the firmware and the
compiler can't disagree. `features` lists only what differs from the preset;
every target file's device loads bytecode, so `bytecode` is on unless you
turn it off. `jet-cli compile rule.jet.json --target jet.target.json`
compiles a single rule for the device.

## Features

Each feature can be left out to save flash. Pick a preset, then turn single
features on or off on top of it (on Zephyr with Kconfig, `CONFIG_JET_MICRO_DATES=n`; with the CMake package,
`target_compile_definitions(microjet PUBLIC MICROJET_DATES=0)`).

| Preset (`MICROJET_PRESET`) | Builds in |
|---|---|
| `MICROJET_PRESET_FULL` (default) | everything below |
| `MICROJET_PRESET_NUMERIC` | bool, int, double, records, lists and lambdas, host functions, memory pools |
| `MICROJET_PRESET_MINIMAL` | bool, int and records, in a fixed buffer |

| Flag | Leaves out when 0 |
|---|---|
| `MICROJET_DOUBLES` | the `double` type and int to double promotion |
| `MICROJET_STRINGS` | the `string` type and its methods |
| `MICROJET_LISTS` | list types, list literals, the list methods and lambdas |
| `MICROJET_DATES` | `time()`, `date()`, `datetime()` and the date methods on int times |
| `MICROJET_HOST_FUNCTIONS` | functions the app provides |
| `MICROJET_ALLOCATOR` | memory from a heap or pool (`microjet_load_json_alloc`) |
| `MICROJET_ERROR_STRINGS` | error messages (codes and positions stay) |
| `MICROJET_LOAD_JSON` | rules as JSON text: the parser and type checker. Set it to 0 on a device that loads only [bytecode](#bytecode). |
| `MICROJET_BYTECODE` | [bytecode](#bytecode). On in the full preset, and whenever `MICROJET_LOAD_JSON` is 0; set it to 1 to add it to another preset. |
| `MICROJET_VERIFY` | off in every preset. Set it to 1 to [verify bytecode](#bytecode) as it loads, on a device that takes bytecode from a source it doesn't trust (about 5 KB). |

A rule that needs a feature this build leaves out fails to load with the code
`unsupported`. Since the overloads that need it are left out too, a call that
matches none of the overloads that remain also reports `unsupported` (not
`type_mismatch`) in a build with any feature left out: the rule may be fine on
a full build. Check rules against the build your devices run before you send
them.

## Size

CI compiles micro-jet for a few microcontrollers at `-Os` and reports the
flash its own code takes, and the stack below (`scripts/micro-size.sh`). The
size depends most on how the device loads rules. At this release:

**Loads JSON** (`MICROJET_BYTECODE=0`). The device checks each rule itself, so
a bad one fails with its path, line and column, and rules need no compile
step.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 68 KB | 57 KB | 38 KB | 34 KB |
| Cortex-M4F | 71 KB | 60 KB | 40 KB | 36 KB |
| RISC-V rv32imc (ESP32-C3) | 78 KB | 65 KB | 44 KB | 39 KB |

**Loads bytecode only** (`MICROJET_LOAD_JSON=0`). The parser and type checker
stay on the server, so the build is about half the size, and rules load 50 to
150 times faster in less than half the memory. Rules are checked when
`jet-cli` compiles them, for the release the device runs.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 34 KB | 25 KB | 18 KB | 16 KB |
| Cortex-M4F | 35 KB | 26 KB | 19 KB | 17 KB |
| RISC-V rv32imc (ESP32-C3) | 39 KB | 29 KB | 20 KB | 18 KB |

**Loads both** costs about 7 KB more than JSON alone: 75, 64, 45 and 40 KB on
a Cortex-M0+. That's the full preset's default; the other presets load JSON
only unless you set `MICROJET_BYTECODE=1`.

Add the C library functions it calls (`snprintf`, `strtod`, `pow`, ...),
which most firmware links already. It has no static data: all the RAM it uses
is the buffers you pass in, or what it takes from your pool.

Nothing in micro-jet recurses, so its stack has a fixed worst case, which CI
adds up from the compiler's frame sizes. With the full preset:

| Target | Load JSON | Load bytecode | Set inputs as JSON | Evaluate | Get outputs as JSON |
|---|---:|---:|---:|---:|---:|
| Cortex-M0+ | 1.3 KB | 0.4 KB | 0.7 KB | 0.9 KB | 0.3 KB |
| Cortex-M4F | 1.1 KB | 0.4 KB | 0.7 KB | 0.9 KB | 0.3 KB |
| RISC-V rv32imc (ESP32-C3) | 1.1 KB | 0.3 KB | 0.7 KB | 0.9 KB | 0.3 KB |

Add what your C library's `snprintf` and `strtod` take; loading calls
`vsnprintf` only to write a problem's message. Evaluating is deepest when a
rule calls a host function, whose own stack comes on top.
