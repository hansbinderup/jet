# Plan: micro-jet, a Jet runtime for embedded targets

Status: proposal. Nothing here is built yet. This page is the plan to agree
on before the first code PR.

micro-jet runs Jet rules on microcontrollers: no `malloc`, one buffer that
the app hands in, no recursion, and no JSON on the device. The core is C99
with a thin C++17 wrapper on top. It runs a **subset** of Jet: every rule
micro-jet accepts gives exactly the same outputs as the full runtimes, and a
rule that uses something micro-jet can't do fails when it is compiled, with
a clear message, not on the device.

## Why not just port `jet.hpp`

The full runtimes are built for servers and apps, and three things in them
don't fit a microcontroller:

| Full runtimes | Problem on a microcontroller |
|---|---|
| Parse JSON and expressions on load (nlohmann/json, recursive descent) | Parser code is large, and the JSON text and parse tree need heap |
| Type check and resolve overloads on load | More code and heap for something that never changes after the rule is written |
| Evaluate by walking the expression tree (`eval()` calls itself) | Stack use grows with expression depth; `max_depth` is 100, too deep for a 1 KB stack |
| Values are tagged, lists and strings are heap allocated | Many small allocations per evaluate (see the memory table in the README) |

So micro-jet splits the work differently. Loading in the full runtimes is
"parse, check, prepare". In micro-jet all of that happens **before** the rule
reaches the device, in a compiler that runs on the server or the build
machine. The device only gets the result: a small, already checked bytecode
blob.

## Tokens or bytecode?

Tokenizing the expressions (keywords and names as numbers instead of text)
would make the rule smaller, but the device would still have to parse the
tokens, build a tree, type check it and walk it. That is most of the code and
all of the recursion we want to remove.

Compiling to bytecode goes one step further and removes all of it:

* Steps are already in dependency order, so the device runs them top to bottom.
* Overloads are resolved, so every instruction knows its types. Values on the
  device carry no type tags.
* `if`, `&&`, `||` and `?:` become jumps, and `map`, `filter`, `all` and
  friends become loops. Nothing on the device calls itself.
* The compiler knows the deepest the value stack can get, and writes it in
  the header. The device checks it fits before running anything.

This is the same split the docs already describe ("load once, evaluate
many"), with "load" moved off the device:

```mermaid
flowchart LR
  rule["rule.jet.json"] --> jetc["micro-jet compiler<br/>(server or build machine)"]
  jetc -->|"rule.mjb<br/>(bytecode, a few hundred bytes)"| dev
  jetc -.->|"rule.h (optional)<br/>input and output ids"| fw["firmware build"]
  subgraph dev["device"]
    load["mj_load: verify, no copy"] --> eval["mj_eval: run on inputs,<br/>inside the app's buffer"]
  end
```

## The feature subset

The rule of thumb: keep what needs no allocation or only a bounded,
predictable amount of it, and leave out what needs a general-purpose heap,
big tables or text formatting.

| | In the first version | Behind a build flag | Not in micro-jet (for now) |
|---|---|---|---|
| **Types** | `bool`, `int` (64-bit, as in the spec), records | `double` (`MJ_DOUBLE`, on by default), `list<T>` of scalars or records (`MJ_LISTS`, on by default), `string` (`MJ_STRINGS`) | `json`, `list<list<T>>`, records that contain lists |
| **Logic** | `if … then … else`, `?:`, `&&`, `\|\|`, `!`, `==`, `!=`, `<` … `>=` | | `??` (only for `json`) |
| **Arithmetic** | `+ - * / %` on `int`, `abs`, `min`, `max`, `clamp`, `pow` | the same on `double`, `floor`, `ceil`, `round`, `round(x, n)`, `sqrt`, `int()`, `double()` from numbers | |
| **Lists** | | `xs[i]`, `size`, `sum`, `min`, `max`, `avg`, `all`, `any`, `count`, `first`, `last`, `map`, `filter`, `take`, `skip`, `reverse`, `in`, list `+` | `sort`, `sort_by`, `distinct` come in a later phase (they need scratch space; see below) |
| **Strings** | | literals, inputs, `==`, `!=`, `<`, `in`, `length`, `contains`, `starts_with`, `ends_with`, `index_of`, `+` | `upper`, `lower`, `trim`, `substring`, `replace`, `split`, `join`, `string()`, `int(s)`, `double(s)` |
| **Dates** | | `year` … `weekday`, `add_days`, `add_months`, `days_between` (`MJ_DATES`; all pure integer maths) | `time(s)`, `date`, `datetime` (string parsing and formatting) |
| **Host functions** | yes, typed C functions with scalar arguments and results | | lambdas, lists or `json` as host arguments |

Notes on the choices:

* **`json` is out** because it is a general tree of unknown shape. On a device
  the data shape is known when the firmware is built, so records cover it.
* **Number formatting and parsing are out** (`string(1.5)`, `double('3.5')`).
  Shortest round-trip double formatting needs a lot of code and tables to
  match the other runtimes exactly. If someone needs it later, it can be its
  own flag.
* **`int` stays 64-bit**, so results match the other runtimes. It is slower
  on 8- and 16-bit parts, but correct. Overflow is checked and reported as an
  error (the spec allows either), since signed overflow is undefined
  behaviour in C.
* **`double` must be 64-bit.** avr-gcc makes `double` 32-bit by default, so
  on such targets the build fails unless `MJ_DOUBLE` is off. A `float` mode
  would give different answers from the other runtimes, so it is not planned.
* **Lambdas can nest** (`orders.all(o => o.items.any(i => …))` is fine once
  lists in records exist), up to a small fixed depth the compiler checks
  (say 4), because each loop keeps its state in a fixed slot, not on the C
  stack.
* **Records are flattened** by the compiler: `order.address.zip` becomes one
  field offset, so nested records cost nothing at run time.
* **The language does not change.** A rule written for micro-jet is a normal
  `.jet.json` that every other runtime runs too, with the same results.

## Memory: one buffer, no malloc

The app owns all memory:

```c
static uint8_t arena[1024];         // the app picks the size
```

* `mj_load` keeps a pointer to the bytecode and copies nothing, so the rule
  can live in flash and be read in place.
* `mj_eval` takes the arena and bump-allocates everything it needs inside it:
  the value stack, one 8-byte slot per step, loop state, and any list or
  string a step builds. Nothing is freed during a run. The next run starts at
  the beginning of the arena again.
* If a run needs more than the arena holds, it stops with
  `MJ_ERR_ARENA_FULL`. It never writes past the end.
* The compiler writes into the header the fixed part (stack, slots, loops)
  and, when it can, an upper bound for the whole run. When the size depends
  on the inputs (`map` over an input list), it writes the bound as a formula
  of the input list lengths, so `mj_arena_needed(&prog, lens)` can tell the
  app before it runs anything.
* `take`, `skip`, `reverse`, `first`, `last` and indexing return views into
  the existing list, so they cost no arena space. `map`, `filter` and list `+`
  copy.
* `sort`, `sort_by` and `distinct` would use a non-recursive bottom-up merge
  sort (stable, as `sort_by` requires), which needs scratch space equal to
  the list. That is why they come later and behind their own flag.

## Bytecode format

All numbers little-endian, read with `memcpy`, so the blob needs no alignment
and works on any MCU.

| Section | Contents |
|---|---|
| Header | magic `MJET`, format version, feature flags used (`DOUBLE`, `LISTS`, `STRINGS`, `DATES`), Jet spec version, counts, max stack depth, arena bound, CRC-32 of the rest |
| Records | for each record type: field count and field types (already flattened) |
| Inputs | type, default value (constant index or "required"), name offset |
| Host functions | name offset and signature, checked against what the firmware registered |
| Constants | ints, doubles, strings, constant lists such as `['DK', 'SE']` |
| Code | one instruction stream; each step ends by storing into its slot |
| Outputs | slot and name offset |
| Names | strings for input, output and host names; `--strip-names` drops them when the firmware uses the generated header instead |

Instructions are a one-byte opcode plus fixed-size operands. Roughly:
`CONST k`, `INPUT i`, `LOAD s`, `STORE s`, `JUMP`, `JUMP_IF_FALSE`, `FIELD f`,
`INDEX`, `LOOP_BEGIN`/`LOOP_NEXT`/`LOOP_END`, `HOST k`, and `OP n`, where `n`
names one overload from the spec (`add_int`, `lt_double`, `contains`, …).

**Stable op numbers.** The full runtimes number overloads by their position
in `spec/jet.spec.json`, which changes whenever an operator is added. That is
fine for code generated in the same build, but bytecode on a device must keep
working with the next firmware. So micro-jet gets its own table,
`spec/micro.json`, that gives each supported overload a fixed number that
never changes. New overloads only get new numbers.

### Verifying on the device

Rules often arrive over the air, so `mj_load` must reject any blob that
could make the VM read or write out of bounds, even a hand-crafted one. It
does one linear pass, with no recursion:

* the CRC, the magic, the format version, and the feature flags against what
  this firmware was built with;
* every index (constant, input, slot, field, host function, jump target) is
  in range, and jumps only go forward except a loop's own back edge;
* the types: it tracks the type of every stack entry through the code (like
  the JVM or eBPF verifiers), so an `int` can never be used as a list
  pointer. Control flow is structured (forward jumps and nested loops only),
  so this stays a single pass;
* the stack never goes above the declared maximum or below zero.

The CRC catches corruption, not tampering. Signing stays the app's job, the
same way the signed-rules prototype in PR 49 left `verify` to the app.

## Compiler

The compiler reuses an existing runtime's parser and type checker, then
lowers the checked tree to bytecode. I suggest building it on the **JavaScript
runtime**:

* it already runs in the sandbox, the `jet-rules` skill and on Node servers;
* the sandbox can then show "fits micro-jet: 312 bytes, 180 B arena" next to
  a rule, and the micro-jet problems inline;
* it ships as part of `@jet-lang/runtime` (`compileMicro(text)` returns the
  bytes and any problems) plus a CLI:

```sh
npx @jet-lang/runtime micro rule.jet.json -o rule.mjb --header rule.h
```

Unsupported features are reported through the normal `validate()` shape, with
a new code `unsupported`:

```json
{ "code": "unsupported", "message": "micro-jet has no json type",
  "path": "inputs.meta", "hint": "declare a record type instead" }
```

Other servers (C#, Python, Rust) can shell out to the CLI or call the JS
compiler. If one of them needs a native compiler later, the bytecode format
and its golden files make that a separate, well-tested piece of work.

## C API

```c
#include "micro_jet.h"

extern const uint8_t rule_mjb[];          /* in flash, or received over the air */
extern const size_t  rule_mjb_len;
static uint8_t arena[1024];

mj_program prog;
mj_status s = mj_load(&prog, rule_mjb, rule_mjb_len, &host_fns);
if (s != MJ_OK) { log_error(mj_status_name(s)); return; }

/* Look names up once, or use MJ_IN_temp etc. from the generated rule.h */
int temp    = mj_input_index(&prog, "temp");
int samples = mj_input_index(&prog, "samples");
int fan     = mj_output_index(&prog, "fan_speed");

mj_run run;
mj_begin(&run, &prog, arena, sizeof arena);
mj_set_double(&run, temp, 21.5);
mj_set_list(&run, samples, readings, n, sizeof readings[0]);  /* a view, no copy */
s = mj_eval(&run);
if (s != MJ_OK) { log_error(mj_status_name(s)); return; }   /* also mj_error_step(&run) */

int64_t speed;
mj_get_int(&run, fan, &speed);
```

* `mj_program` and `mj_run` are plain structs of fixed size that the app
  places wherever it likes (static, stack, its own pool).
* Every setter and getter checks the type against the rule and returns
  `MJ_ERR_TYPE` instead of guessing. A required input that was never set is
  `MJ_ERR_MISSING_INPUT`.
* Errors are status codes plus the failing step's index. Messages as text are
  behind `MJ_ERROR_STRINGS`, so a build that doesn't want the strings in
  flash doesn't pay for them.
* Record inputs: the generated `rule.h` declares a C struct per record with
  the layout the bytecode expects (8-byte slots in field order), so
  `mj_set_list` can take an array of them directly. The bytecode stores a hash
  of each layout, and `mj_load` with the header refuses a rule whose records
  changed shape.
* Host functions are registered as a table of `{name, signature, fn}`;
  `mj_load` checks every host function the rule calls is there with the same
  signature, which is the device-side version of the full runtimes' load
  check.

## C++ wrapper

A single header over the C core for C++17 firmware built with
`-fno-exceptions -fno-rtti` and no heap:

```cpp
#include <micro_jet.hpp>

static mj::Arena<1024> arena;

auto prog = mj::Program::load(rule_bytes, host_fns);  // mj::Result<mj::Program>
if (!prog) { log(prog.error().name()); return; }

auto temp = prog->input<double>("temp");               // typed handle, checked once
auto fan  = prog->output<std::int64_t>("fan_speed");

auto run = prog->run(arena);
run.set(temp, 21.5);
if (auto r = run.eval(); !r) { log(r.error().name()); return; }
std::int64_t speed = run.get(fan);
```

Typed handles move the type checks to set-up time, so the hot path is the
same as the C one. Lists take `mj::Span<const T>` (a tiny span, since
`std::span` is C++20).

## How it fits the repository

It follows the existing pack layout, so operators are still defined once:

```
spec/micro.json            the supported overload ids, their fixed op numbers, and the feature flag each needs
langs/c-micro/ops.c        one tagged function per supported overload (// jet:op add_int)
langs/c-micro/*.in         the VM, the verifier, the arena, the C API
langs/c-micro/micro_jet.hpp  the C++ wrapper
langs/js/micro.js          the compiler (bytecode lowering), spliced into jet.js
conformance/micro/         runner: compile each case with the JS compiler, run it in the C VM
fuzz/c-micro/              libFuzzer harness for mj_load and mj_eval on random bytes
```

* The generator learns a `profile` key in `pack.json`: a pack with a profile
  only has to implement the ids in it, and its `@@OP_ENUM@@` uses the fixed
  numbers from `spec/micro.json` instead of positions.
* `generator/generate.py c-micro` writes `dist/c-micro/micro_jet.h`,
  `micro_jet.c` and `micro_jet.hpp`.
* **Conformance:** every existing case runs through the compiler. A case that
  only uses supported features must give the same outputs as everywhere
  else; a case that doesn't must fail to compile with `unsupported`. The
  runner reports both counts, so coverage is visible in CI. Inputs and
  outputs travel as a small test-only binary format that the JS side writes
  and the C runner reads, so the device code never needs JSON, not even in
  tests.
* **Golden files:** `conformance/micro/golden/` keeps the bytecode for a
  handful of rules, so a compiler change that alters the format shows up in
  review, and a future second compiler can be checked against it.
* **Fuzzing:** the contract from `fuzz/README.md`, plus: `mj_load` on any
  bytes never crashes and either rejects them or accepts a blob that then
  runs without any out-of-bounds access, under ASan and UBSan. A second
  harness compiles random valid rules and compares micro-jet with the JS
  runtime.
* **Size check in CI:** build the core with `arm-none-eabi-gcc -Os` for
  Cortex-M0+ and Cortex-M4 and report flash and RAM for each flag set, the
  way the bench job reports speed. Targets to aim for (to be measured, not
  promises): core with ints and bools under 6 KB of flash, with `double`,
  lists and strings under 16 KB, and no static RAM beyond what the app
  passes in.
* **Releases:** same version as everything else. New assets
  `micro_jet.h`, `micro_jet.c`, `micro_jet.hpp` and a CMake package
  `jet::micro`; Zephyr, ESP-IDF and PlatformIO packaging can follow.

## Phases (one PR each)

Each phase is useful on its own and passes CI before the next starts.

1. `docs: plan a micro-jet runtime for embedded targets` (this page).
2. `feat(micro): bytecode format and compiler for bool and int rules`:
   `spec/micro.json`, the compiler in JS, the `unsupported` code, golden files.
3. `feat(micro): C runtime for bool and int rules`: VM, verifier, arena, C API,
   conformance runner, CI job with sanitizers, size report.
4. `feat(micro): doubles and records`.
5. `feat(micro): lists and lambdas` (views, loops, arena bounds).
6. `feat(micro): strings and host functions`.
7. `feat(micro): C++ wrapper` with `-fno-exceptions` example and CMake package.
8. `test(fuzz): micro-jet verifier and differential fuzzing`.
9. `feat(micro): dates`, then `sort`, `sort_by` and `distinct`.
10. `docs(micro): language guide`, and a "fits micro-jet" badge in the sandbox.

## Open questions

1. **Compiler in JS?** I suggest JS for the reasons above. If your servers
   are mostly C++ and you'd rather compile there, the C++ runtime's checker
   works just as well; only one of them should own it.
2. **Does a device ever need to take a `.jet.json` directly**, with no server
   or build step in between? The plan assumes no. If yes, that is a much
   bigger runtime (parser and checker on the device).
3. **Which parts matter most?** Cortex-M0+, M4, ESP32 or 8-bit AVR changes
   the size targets and whether `double` and 64-bit `int` are reasonable
   defaults.
4. **Name:** `micro-jet` for the runtime, `mj_` for the C prefix, `.mjb` for
   the bytecode files, `c-micro` for the language pack. Happy to change any of
   these.
