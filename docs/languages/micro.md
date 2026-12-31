# micro-jet: Jet for microcontrollers

micro-jet runs Jet rules on devices such as the ESP32 and Cortex-M chips. It
loads the same `.jet.json` text as every other runtime and gives the same
results, with three differences that suit firmware:

| | |
|---|---|
| **No malloc** | You choose where [memory](#memory) comes from: one fixed buffer, or a heap or pool of your own. Too little of it is an error, `MICROJET_ERR_NO_MEMORY`, never a write past the end. |
| **No recursion** | The call stack stays small: a rule nested 95 levels deep runs in a 32 KB thread stack. |
| **A subset of Jet** | Everything except the `json` type, and you can leave out more to save flash ([Features](#features)). A rule that needs something this build doesn't have fails to load, with the code `unsupported`. |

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
      revision: v1.0.1  # x-release-please-version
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

[`zephyr/samples/micro-jet`](../../zephyr/samples/micro-jet) is a sample app. The
programs on [the site's micro-jet page](https://hansbinderup.github.io/jet/#micro)
are Zephyr apps too.

### CMake

Each [release](https://github.com/hansbinderup/jet/releases) has a CMake
package, `jet-micro-X.Y.Z.tar.gz`, with one target: `microjet::microjet`.

**FetchContent**:

```cmake
include(FetchContent)
set(JET_VERSION 1.0.1)  # x-release-please-version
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

## Load and evaluate

```cpp tab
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

```c tab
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

Nothing throws. In C++, getters return a `Result<T>`: check `ok()` or use
`value_or()`. In C, look an input or output up once and keep its index.

### Inputs and outputs as JSON

A run also takes its inputs as a JSON object, like every other runtime, and
writes its outputs the same way:

```cpp tab
run.set_json(R"({"temp": 21.5, "room": "kitchen"})");
run.eval();
char out[256];
run.outputs_json(out);                 // {"fan":2}
```

```c tab
char out[256];
microjet_set_inputs_json(&run, json, json_len);
microjet_eval(&run);
microjet_get_outputs_json(&run, out, sizeof out, NULL);   // {"fan":2}
```

In C++, `microjet::evaluate(rules, inputs_json, out)` does it all at once.

### Records

Set and read a record field by field (`microjet_input_field`,
`microjet_set_field_int`, `microjet_get_field_double`, ...) or as JSON. Set every
field of a record input: with only some of them, `microjet_eval` returns
`MICROJET_ERR_MISSING_INPUT`, and the run's error names the missing one.

## Using your own JSON library

micro-jet reads and writes JSON itself, so it works next to the library your
firmware already has (ArduinoJson, Zephyr's JSON API, cJSON, ...):

| | Inputs | Outputs |
|---|---|---|
| **As text** | Serialize them with your library, then `microjet_set_inputs_json` | `microjet_get_outputs_json`, then parse the text |
| **Without JSON text** | Typed setters, such as `microjet_set_int` | Typed getters, such as `microjet_get_int` |

Host functions get their arguments as JSON text and return JSON text.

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

![The buffer while loading: the program grows from the start and the parser's scratch space takes the rest. After loading: the program stays at the start, and the rest is free for runs, which reuse it every time.](../assets/micro-buffer.svg)

Evaluating again reuses the same space.

How big the buffer needs to be depends on the rule and its inputs. Load your
rules on a desktop first and measure. A buffer that is too small is never a
crash: you get `MICROJET_ERR_NO_MEMORY`.

| Needed for | How much |
|---|---|
| Keeping the program | `microjet_program_size`, or `Program::size()` in C++ |
| Loading it | about two and a half times the program, since it is parsed and checked one step at a time |
| A run | at least `microjet_run_size`, or `Program::run_size()` in C++ |
| Lists and strings in a run | the largest you expect, on top of that |

For the rules in [`bench/cases`](../../bench/cases) on a 64-bit desktop (a
32-bit microcontroller needs less, since its pointers are half the size):

| Rule | Program | Buffer to load it | Arena to evaluate it |
|---|---:|---:|---:|
| `shipping`: 4 steps | 726 B | 1.8 KB | 0.4 KB |
| `checkout`: 13 steps over 12 cart lines | 1.5 KB | 3.6 KB | 1.2 KB |
| `orders-10k`: 7 steps over 10,000 orders | 1.0 KB | 2.4 KB | 830 KB (625 KB of it the inputs) |

A step gives back the lists and strings it made on the way. So a run needs room
for its inputs, the results of the steps, and the most that one step makes at a
time.

#### Reusing a run

A run can live as long as the program and be evaluated again and again. Setting
an input discards the last evaluation's outputs and the space they used.

* **Bool, int and double inputs:** a loop of `set` and `eval` never grows.
* **String, list and record inputs** are copied into the arena, and a new value
  doesn't free the one it replaces. Call `microjet_reset(&run)` (`run.reset()`)
  before each round of inputs: it forgets every input and frees their space.

```cpp
microjet::Run run(rules);
for (;;) {
    run.reset();
    run.set("mode", read_mode());       // a string
    run.set("temp", read_temp());
    if (run.eval() == MICROJET_OK) apply(run.get_int("fan").value_or(0));
}
```

#### Several tasks

A loaded program is read-only, so tasks can share it, but a run belongs to one
task at a time. The free part of the buffer holds one run. Give each further run
an arena of its own, or an allocator that is thread-safe:

```cpp tab
microjet::Run run(rules, arena);
```

```c tab
microjet_begin_in(&run, &prog, arena, sizeof arena);
```

### A memory pool

Any heap or pool works: Zephyr's `k_heap`, FreeRTOS's `pvPortMalloc`, TLSF, a
`std::pmr` resource, or plain `malloc`. You write an allocator of two functions,
allocate and free. Here it is over a Zephyr `k_heap`:

```cpp tab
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

```c tab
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

> [!WARNING]
> Don't let the allocator wait. When the heap is full, return `nullptr`
> (`K_NO_WAIT` does that), and micro-jet reports `MICROJET_ERR_NO_MEMORY`.

A `k_heap` is thread-safe, so programs and runs in several threads can share one.

#### In C++

* **Swapping a rule** is an assignment: `thermostat = Rules::parse(new_text);`.
  Programs and runs are move-only and free what they hold, so they can live in
  containers and class members. Don't move a program while it has runs.
* **An allocator with state**, such as a heap picked at run time, is passed by
  reference and must outlive the programs and runs that use it.
* **`microjet::Pmr`** adapts a `std::pmr::memory_resource` where the toolchain has
  one (not on Zephyr).

```cpp
struct KHeap {
    k_heap* heap;
    void* allocate(std::size_t n) { return k_heap_alloc(heap, n, K_NO_WAIT); }
    void deallocate(void* p) { k_heap_free(heap, p); }
};
KHeap pool{&rules_heap};
auto rules = microjet::Program<KHeap>::parse(text, pool);
```

#### How it uses the pool

| | Takes | Gives back |
|---|---|---|
| **Loading** | A block of `MICROJET_LOAD_SIZE` (4 KB), doubled until the rule fits | That block, once the program has one of exactly its own size: well under 1 KB for a small rule |
| **A run** | Chunks of `MICROJET_CHUNK_SIZE` (1 KB) as it needs them, and one of its own for a bigger list or string | Its chunks when you evaluate again, call `reset()` or end it, so a long-lived run stays flat |

* **Set a cap** with `max_bytes`, the last argument of `parse` or the field of
  `microjet_allocator`, so one bad rule or input can't drain the pool. It limits
  what one program, and one run, holds at a time. A run gets its own with
  `microjet_begin_alloc(&run, &prog, &capped)`.
* **Fixed-size blocks** (`k_mem_slab`) work if `MICROJET_CHUNK_SIZE` matches the
  block size, but a list bigger than one block can't be evaluated.

`MICROJET_ALLOCATOR=0` leaves pool support out (about 1.5 KB of flash); the
`MINIMAL` preset does.

## Host functions

Functions the app provides work as in the other runtimes: a name, a signature
and a callback. It gets its arguments as a JSON array and writes its result as
JSON.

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

* A result that doesn't fit in `result_size` is never used. Let `snprintf` cut it
  off, and evaluating returns `MICROJET_ERR_NO_MEMORY`.
* A double argument that is nan or infinite arrives as `null`, since JSON can't
  hold it.

## Errors

| Status | From | Means |
|---|---|---|
| `MICROJET_ERR_LOAD` | loading | The rule is wrong, or `unsupported`. The `microjet_problem` has the code, path, line, column and message, as `validate` gives them in the other runtimes. |
| `MICROJET_ERR_NO_MEMORY` | loading, evaluating | A buffer you passed in is too small, or the pool is out of memory or past its cap. |
| `MICROJET_ERR_RUNTIME` | evaluating | Division by zero, overflow, index out of range, a host function failed. |
| `MICROJET_ERR_INPUT`, `MICROJET_ERR_MISSING_INPUT` | evaluating | These inputs are wrong. The program is fine and can evaluate the next inputs. |
| `MICROJET_ERR_TYPE`, `MICROJET_ERR_INDEX` | setters, getters | The app asked for the wrong type, or an input or output that doesn't exist. |
| `MICROJET_ERR_NOT_EVALUATED` | getters | There are no outputs to read: evaluating failed, or an input was set since. |

## Bytecode

A device can load rules compiled ahead of time, as bytecode, instead of JSON.
They load 4 to 10 times faster in less than half the memory, and a build that
loads nothing else takes less than half the flash (see [Size](#size)).

```sh
jet-cli compile shipping.jet.json        # writes shipping.jetb
```

```c
microjet_load_bytecode(&prog, bytes, len, buf, sizeof buf, &problem);
```

[Bytecode](bytecode.md) covers compiling from each language, loading, and the
checksum and verifier.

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

> [!NOTE]
> A rule that needs a feature this build leaves out fails to load with the code
> `unsupported`. In such a build a call with the wrong types also says
> `unsupported`, not `type_mismatch`, since the rule may be fine on a full build.
> Check rules against the build your devices run before you send them.

## Size

### Flash

The size depends most on how the device loads rules. These are micro-jet's own
code at `-Os`, measured by CI (`scripts/micro-size.sh`).

**Loads JSON** (`MICROJET_BYTECODE=0`): the device checks each rule itself, and
rules need no compile step.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 68 KB | 57 KB | 38 KB | 34 KB |
| Cortex-M4F | 71 KB | 60 KB | 40 KB | 36 KB |
| RISC-V rv32imc (ESP32-C3) | 78 KB | 65 KB | 44 KB | 39 KB |

**Loads bytecode only** (`MICROJET_LOAD_JSON=0`): the parser and type checker stay
on the server, so the build is about half the size.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 34 KB | 25 KB | 18 KB | 16 KB |
| Cortex-M4F | 35 KB | 26 KB | 19 KB | 17 KB |
| RISC-V rv32imc (ESP32-C3) | 39 KB | 29 KB | 20 KB | 18 KB |

**Loads both** costs about 7 KB more than JSON alone: 75, 64, 45 and 40 KB on
a Cortex-M0+. That's the full preset's default; the other presets load JSON
only unless you set `MICROJET_BYTECODE=1`.

Add the C library functions it calls (`snprintf`, `strtod`, `pow`, ...), which
most firmware links already.

### RAM and stack

micro-jet has no static data: all the RAM it uses is the buffers you pass in, or
what it takes from your pool.

Nothing in it recurses, so its stack has a fixed worst case. With the full preset:

| Target | Load JSON | Load bytecode | Set inputs as JSON | Evaluate | Get outputs as JSON |
|---|---:|---:|---:|---:|---:|
| Cortex-M0+ | 1.3 KB | 0.4 KB | 0.7 KB | 0.9 KB | 0.3 KB |
| Cortex-M4F | 1.1 KB | 0.4 KB | 0.7 KB | 0.9 KB | 0.3 KB |
| RISC-V rv32imc (ESP32-C3) | 1.1 KB | 0.3 KB | 0.7 KB | 0.9 KB | 0.3 KB |

Add what your C library's `snprintf` and `strtod` take; loading calls
`vsnprintf` only to write a problem's message. Evaluating is deepest when a
rule calls a host function, whose own stack comes on top.
