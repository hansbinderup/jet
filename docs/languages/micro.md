# micro-jet: Jet for microcontrollers

micro-jet runs Jet rules on devices such as the ESP32 and Cortex-M chips. It
loads the same `.jet.json` text as every other runtime and gives the same
results, with three differences that suit firmware:

- **No malloc.** The app passes in every buffer. A rule or an input that needs
  more space than it has fails with `MICROJET_ERR_NO_MEMORY`; nothing is
  written past the end of a buffer.
- **No recursion.** Parsing, checking and evaluating use loops and explicit
  stacks in those buffers, so the call stack stays small (the tests load and
  run a rule nested 95 levels deep in a 32 KB thread stack).
- **A subset of Jet.** Everything except the `json` type, and you can leave
  out more to save flash ([Features](#features)). A rule that needs something
  this build doesn't have fails to load with the problem code `unsupported`,
  so a device never evaluates a rule it can't run the same way as the server.

The core is C99 in one header, `microjet.h`. `microjet.hpp` is a C++17 layer
over it that needs no exceptions, RTTI or heap.

## Install

Each [release](https://github.com/hansbinderup/jet/releases) has a CMake
package, `jet-micro-X.Y.Z.tar.gz`, with one target: `microjet::microjet`.

**FetchContent**:

```cmake
include(FetchContent)
set(JET_VERSION 0.5.1)  # x-release-please-version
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

**ESP-IDF, or no CMake package**: download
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

static unsigned char program_buf[2048], scratch[8192], arena[2048];

// Load once, when the rule arrives: parses and type-checks it into program_buf.
auto rules = microjet::Program::parse(rule_text, program_buf, scratch);
if (!rules) {
    char why[200];
    rules.describe(why, sizeof why);   // steps.total, column 12: unknown name 'qty'
    report(why);                       // keep running the rule you have
}

// Evaluate as often as you like.
microjet::Run run(rules, arena);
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

or all at once: `microjet::evaluate(rules, inputs_json, out, sizeof out, arena, sizeof arena)`.

Getters return `Result<T>`: check `ok()` or use `value_or()`. Nothing throws.

## Load and evaluate (C)

```c
#include "microjet.h"

static unsigned char program_buf[2048], scratch[8192], arena[2048];
microjet_program prog;
microjet_problem problem;

if (microjet_load_json(&prog, text, len, program_buf, sizeof program_buf,
                       scratch, sizeof scratch, &problem) != MICROJET_OK) {
    char why[200];
    microjet_problem_format(&problem, why, sizeof why);
    report(why);
}

int temp = microjet_input_index(&prog, "temp");   // look indexes up once
int fan = microjet_output_index(&prog, "fan");

microjet_run run;
microjet_begin(&run, &prog, arena, sizeof arena);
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

## Buffers

| Buffer | Holds | Lives |
|---|---|---|
| program | the loaded rule | as long as you use the program |
| scratch | the parser's work | only during the load call; reuse it for anything, such as the arena |
| arena | one run's inputs, outputs, and the lists and strings the rule makes | per run; evaluating again reuses it |

How big each one needs to be depends on the rule and its inputs. Load your
rules on a desktop first: `microjet_program_size` (`Program::size()`) says how
much of the program buffer a rule used, and `microjet_run_size`
(`Program::run_size()`) the least arena a run needs before any lists or
strings. Then leave room for the largest lists and strings you expect. A
buffer that is too small is never a crash: loading or evaluating returns
`MICROJET_ERR_NO_MEMORY`.

A loaded program is read-only, so several runs, each with its own arena, can
evaluate it at the same time.

## Host functions

Functions the app provides work as in the other runtimes: a name, a signature
and a callback that gets its arguments as a JSON array and writes its result
as JSON.

```c
static int shout(void* user, const char* args, size_t args_len, char* result, size_t result_size) {
    // args is ["text"]; write the result as JSON. Return nonzero to fail, with result as the message.
    ...
}

static const microjet_function functions[] = {{"shout", "string -> string", shout, NULL}};
microjet_load_json_with(&prog, text, len, functions, 1, program_buf, sizeof program_buf,
                        scratch, sizeof scratch, &problem);
```

The rule calls it as a method on its first argument: `name.shout()`.

## Errors

| Status | From | Means |
|---|---|---|
| `MICROJET_ERR_LOAD` | loading | The rule is wrong, or `unsupported`. The `microjet_problem` has the code, path, line, column and message, as `validate` gives them in the other runtimes. |
| `MICROJET_ERR_NO_MEMORY` | loading, evaluating | A buffer you passed in is too small. |
| `MICROJET_ERR_RUNTIME` | evaluating | Division by zero, overflow, index out of range, a host function failed. |
| `MICROJET_ERR_INPUT`, `MICROJET_ERR_MISSING_INPUT` | evaluating | These inputs are wrong. The program is fine and can evaluate the next inputs. |
| `MICROJET_ERR_TYPE`, `MICROJET_ERR_INDEX` | setters, getters | The app asked for the wrong type, or an input or output that doesn't exist. |

## Features

Each feature can be left out to save flash. Pick a preset, then turn single
features on or off on top of it (with the CMake package,
`target_compile_definitions(microjet PUBLIC MICROJET_DATES=0)`).

| Preset (`MICROJET_PRESET`) | Builds in |
|---|---|
| `MICROJET_PRESET_FULL` (default) | everything below |
| `MICROJET_PRESET_NUMERIC` | bool, int, double, records, lists and lambdas, host functions |
| `MICROJET_PRESET_MINIMAL` | bool, int and records |

| Flag | Leaves out when 0 |
|---|---|
| `MICROJET_DOUBLES` | the `double` type and int to double promotion |
| `MICROJET_STRINGS` | the `string` type and its methods |
| `MICROJET_LISTS` | list types, list literals, the list methods and lambdas |
| `MICROJET_DATES` | `time()`, `date()`, `datetime()` and the date methods on int times |
| `MICROJET_HOST_FUNCTIONS` | functions the app provides |
| `MICROJET_ERROR_STRINGS` | error messages (codes and positions stay) |

A rule that needs a feature this build leaves out fails to load with the code
`unsupported`. Since the overloads that need it are left out too, a call that
matches none of the overloads that remain also reports `unsupported` (not
`type_mismatch`) in a build with any feature left out: the rule may be fine on
a full build. Check rules against the build your devices run before you send
them.

## Size

CI compiles micro-jet for a few microcontrollers at `-Os` and reports the
flash its own code takes (`scripts/micro-size.sh`). At this release:

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---|---|---|---|
| Cortex-M0+ | 66 KB | 54 KB | 37 KB | 34 KB |
| Cortex-M4F | 68 KB | 57 KB | 39 KB | 35 KB |
| RISC-V rv32imc (ESP32-C3) | 74 KB | 61 KB | 42 KB | 38 KB |

Add the C library functions it calls (`snprintf`, `strtod`, `pow`, ...),
which most firmware links already. It has no static data: all the RAM it uses
is the buffers you pass in.
