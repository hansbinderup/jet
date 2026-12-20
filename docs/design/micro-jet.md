# Plan: micro-jet, a Jet runtime for embedded targets

Status: proposal. Nothing here is built yet. This page is the plan to agree
on before the first code PR.

micro-jet runs Jet rules on microcontrollers: no `malloc`, buffers that the
app hands in, and no recursion. The core is C99 with a thin C++17 wrapper on
top. It runs a **subset** of Jet: every rule micro-jet accepts gives exactly
the same outputs as the full runtimes, and a rule that uses something
micro-jet can't do fails to load with a clear message.

It is aimed at ESP32-class chips first: the device takes the rule's
`.jet.json` text, exactly what every other runtime takes, and loads it
itself. A compiled bytecode format, for chips too small to parse JSON and
for faster loading everywhere, comes later as its own format that every
runtime can read and write (see [Later](#later-a-compiled-format-for-every-runtime)).

## Why not just port `jet.hpp`

The full runtimes are built for servers and apps, and four things in them
don't fit a microcontroller:

| Full runtimes | Problem on a microcontroller |
|---|---|
| Parse the whole JSON into a tree first (nlohmann/json), then parse expressions by recursive descent | Large code, heap for the tree, and stack use that grows with nesting |
| Keep the parsed expression tree after loading | Many small heap objects that live as long as the program |
| Evaluate by walking that tree (`eval()` calls itself) | Stack use grows with expression depth; `max_depth` is 100, too deep for a small task stack |
| Values are tagged, lists and strings are heap allocated | Many small allocations per evaluate (see the memory table in the README) |

So micro-jet keeps Jet's "load once, evaluate many" split, but does each half
differently:

* **Loading** reads the JSON as a stream of tokens without building a tree,
  parses expressions with explicit stacks instead of recursion, type checks
  them, and turns them into bytecode. All of it happens inside buffers the
  app passes in.
* **Evaluating** runs that bytecode in a flat loop. Nothing calls itself.

## Why bytecode

Tokenizing the rule (keywords and names as numbers instead of text) would
make it smaller, but the device would still have to parse the tokens, build a
tree, type check it and walk it on every evaluate. Bytecode does that work
once, when the rule is loaded:

* Steps are already in dependency order, so they run top to bottom.
* Overloads are resolved, so every instruction knows its types. Values carry
  no type tags.
* `if`, `&&`, `||` and `?:` become jumps, and `map`, `filter`, `all` and
  friends become loops.
* The loader knows the deepest the value stack can get, and records it in the
  program. The evaluator checks it fits before running anything.

This bytecode is internal at first: it lives in the app's buffer and is
never saved or sent anywhere, so its layout can change freely between
versions. It is also the natural starting point for the shared compiled
format later.

```mermaid
flowchart LR
  json["rule.jet.json<br/>(same file as every runtime)"] --> lj
  subgraph dev["ESP32-class device"]
    lj["mj_load_json<br/>stream JSON, parse, type check,<br/>lower to bytecode"] --> prog["program<br/>(app's buffer)"]
    prog --> ev["mj_eval<br/>flat loop, app's arena"]
    in["inputs"] --> ev --> out["outputs"]
  end
```

## Loading JSON on the device

This is the part that makes micro-jet different from "a small VM". It has to
read untrusted text without recursion and without a heap.

* **JSON reader.** A pull tokenizer (in the style of jsmn): it hands out one
  token at a time and never builds a tree. A Jet program has a fixed shape
  (`types`, `inputs`, `steps`, `outputs` are one or two levels deep), so the
  loader walks it with a small state machine and rejects anything deeper.
  String escapes are decoded in place into the scratch buffer.
* **Expression parser.** Precedence climbing driven by the same generated
  `@@BINARY@@` and `@@UNARY@@` tables as the other runtimes, but with an
  explicit operator stack and operand stack (shunting-yard style) instead of
  recursive calls. Calls, `[index]`, lambdas and `if … then … else` push
  markers on the same stacks. Both stacks are sized by `max_depth` (100), so
  deep expressions are a `syntax` error, exactly as the spec says, and never
  a stack overflow.
* **Flat expression arrays.** The parser emits nodes in post-order into one
  array, where a node refers to its children by index. Type checking is then
  a single forward pass over the array (children always come before their
  parent), and lowering to bytecode is another.
* **Step order.** A topological sort with an explicit work list (Kahn's
  algorithm) orders the steps and finds cycles.
* **Names.** Input, step, record and field names are only needed while
  loading. Afterwards the program keeps input and output names (for
  `mj_input_index`), and nothing else.
* **Problems.** Loading stops at the first problem and reports the same
  `code` values as `validate()` in the other runtimes, plus a new
  `unsupported` code, with the section, the step or input index, the line
  and the column. The text message (`Order has no field 'qnty'`) and the
  "did you mean" hint are behind `MJ_ERROR_STRINGS`, since they cost flash.
  Collecting every problem at once (`validate()`) stays a job for the full
  runtimes and the sandbox.

The same loader also builds for a desktop as a small `mjc --check
rule.jet.json` tool, so a server or CI can check that a rule fits micro-jet
before it is sent to devices.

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
  lists in records exist), up to a small fixed depth the loader checks
  (say 4), because each loop keeps its state in a fixed slot, not on the C
  stack.
* **Records are flattened** by the loader: `order.address.zip` becomes one
  field offset, so nested records cost nothing at run time.
* **The language does not change.** A rule written for micro-jet is a normal
  `.jet.json` that every other runtime runs too, with the same results.

## Memory: the app's buffers, no malloc

The app owns all memory and picks the sizes:

```c
static uint8_t program_buf[2048];   // the loaded program, kept
static uint8_t arena[4096];         // scratch while loading, then every evaluate
```

* **Loading JSON** (`mj_load_json`) needs two buffers: one that keeps the
  loaded program (bytecode and tables, usually a few hundred bytes up to a
  couple of KB) for as long as the app uses it, and a scratch buffer that is
  only used while loading (the parse tables, the expression stacks and the
  flat expression arrays). The scratch buffer is free again as soon as
  `mj_load_json` returns, so the app can pass its evaluate arena for it.
* `mj_eval` takes the arena and bump-allocates everything it needs inside it:
  the value stack, one 8-byte slot per step, loop state, and any list or
  string a step builds. Nothing is freed during a run. The next run starts at
  the beginning of the arena again.
* If a run needs more than the arena holds, it stops with
  `MJ_ERR_ARENA_FULL`. It never writes past the end.
* The loader records in the program the fixed part (stack, slots, loops)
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

## The loaded program

`mj_load_json` turns the rule into a few tables and one instruction stream in
the program buffer: record layouts (already flattened), inputs with their
defaults, constants (ints, doubles, strings, constant lists such as
`['DK', 'SE']`), host functions, the code, and the output slots.

Instructions are a one-byte opcode plus fixed-size operands. Roughly:
`CONST k`, `INPUT i`, `LOAD s`, `STORE s`, `JUMP`, `JUMP_IF_FALSE`, `FIELD f`,
`INDEX`, `LOOP_BEGIN`/`LOOP_NEXT`/`LOOP_END`, `HOST k`, and `OP n`, where `n`
is the overload's `Op` number from the generated enum (`add_int`,
`lt_double`, `contains`, …). Each step ends by storing into its slot, and the
steps run in dependency order.

Since the loader made the code itself and nobody else can hand it in, the
evaluator trusts it: no verifier is needed yet.

## C API

ESP32-class, loading the JSON on the device:

```c
#include "micro_jet.h"

static uint8_t program_buf[2048];   /* keeps the loaded program */
static uint8_t arena[4096];         /* scratch while loading, then every evaluate */

mj_program prog;
mj_problem problem;
mj_status s = mj_load_json(&prog, rule_json, rule_json_len,
                           program_buf, sizeof program_buf,
                           arena, sizeof arena, &host_fns, &problem);
if (s != MJ_OK) { report(&problem); return; }   /* keep running the old rule */
```

Then, on every evaluate:

```c
/* Look names up once, after loading */
int temp    = mj_input_index(&prog, "temp");
int samples = mj_input_index(&prog, "samples");
int fan     = mj_output_index(&prog, "fan_speed");

mj_run run;
mj_begin(&run, &prog, arena, sizeof arena);
mj_set_double(&run, temp, 21.5);
mj_set_list(&run, samples, readings, n, sizeof readings[0]);  /* a view, no copy */
s = mj_eval(&run);
if (s != MJ_OK) { log_error(mj_status_name(s)); return; }    /* also mj_error_step(&run) */

int64_t speed;
mj_get_int(&run, fan, &speed);
```

* `mj_program` and `mj_run` are plain structs of fixed size that the app
  places wherever it likes (static, stack, its own pool).
* Every setter and getter checks the type against the rule and returns
  `MJ_ERR_TYPE` instead of guessing. A required input that was never set is
  `MJ_ERR_MISSING_INPUT`.
* `mj_set_inputs_json` and `mj_get_outputs_json` read and write the same
  JSON objects as the other runtimes, for apps whose inputs arrive as JSON
  anyway. They use the same pull tokenizer, so they add little code.
* Errors are status codes plus the failing step's index. Messages as text are
  behind `MJ_ERROR_STRINGS`.
* Record inputs: a record is laid out as 8-byte slots in field order, so the
  app can pass an array of matching C structs to `mj_set_list` directly
  (`mjc --header` can write those structs for a rule).
* Host functions are registered as a table of `{name, signature, fn}`;
  loading checks every host function the rule calls is there with the same
  signature, as the full runtimes do.
* Programs are read-only after loading, so several tasks can evaluate the
  same program at once, each with its own `mj_run` and arena.

## C++ wrapper

A single header over the C core for C++17 firmware built with
`-fno-exceptions -fno-rtti` and no heap:

```cpp
#include <micro_jet.hpp>

static mj::Arena<1024> arena;

static std::uint8_t program_buf[2048];

auto prog = mj::Program::load_json(rule_json, program_buf, arena, host_fns);
if (!prog) { log(prog.error().name()); return; }      // mj::Result<mj::Program>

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
spec/micro.json              the supported overload ids and the build flag each needs
langs/c-micro/ops.c          one tagged function per supported overload (// jet:op add_int)
langs/c-micro/*.in           JSON loader, expression parser, type checker, lowering, verifier, VM, C API
langs/c-micro/micro_jet.hpp  the C++ wrapper
langs/c-micro/mjc.c          the desktop check tool around the loader
conformance/c-micro/         runner for the shared conformance cases
fuzz/c-micro/                libFuzzer harnesses
```

* The generator learns a `profile` key in `pack.json`: a pack with a profile
  only has to implement the ids in it. The type checker uses
  the generated `@@RESOLVE@@` table filtered to the profile, so a rule that
  calls `upper()` fails with `unsupported`, not `unknown_method`.
* `generator/generate.py c-micro` writes `dist/c-micro/micro_jet.h`,
  `micro_jet.c` and `micro_jet.hpp`.
* **Conformance:** the runner loads every existing case's JSON with
  `mj_load_json` and its inputs with `mj_set_inputs_json`, so it tests the
  device code path itself. A case that only uses supported features must give
  the same outputs as everywhere else; a case that doesn't must fail with
  `unsupported`. The runner reports both counts, so coverage is visible in
  CI.
* **Fuzzing:** the harness takes the same input files as the other fuzzers
  (program JSON, a NUL, inputs JSON) and checks the same contract from
  `fuzz/README.md`, under ASan and UBSan, plus one more: no input may make
  the loader or the evaluator use more of a buffer than it was given.
* **Size check in CI:** build for the ESP32 (Xtensa and RISC-V, `-Os`) for
  each set of build flags, and report flash and RAM, the way the bench job
  reports speed. Targets to aim for, to be measured, not promises: everything
  including the JSON loader under 40 KB of flash, a typical rule loading in
  under 4 KB of scratch, and no static RAM beyond the buffers the app passes
  in.
* **Releases:** same version as everything else. New assets
  `micro_jet.h`, `micro_jet.c`, `micro_jet.hpp`, and a CMake
  package `jet::micro`. An ESP-IDF component comes with the docs; Zephyr and
  PlatformIO can follow.

## Later: a compiled format for every runtime

Once JSON loading works, the internal program can be written out as a
compiled rule file. Making it a **Jet-wide format**, not a micro-jet one,
means every runtime can export and load it: a server checks a rule once and
ships the compiled file, apps load it without parsing or type checking, and
chips too small for the JSON loader can still run rules. This needs its own
plan; the outline so far:

All numbers little-endian, read with `memcpy`, so the blob needs no alignment
and works on any MCU.

| Section | Contents |
|---|---|
| Header | magic, format version, features used (so micro-jet can refuse a file that needs something its build left out), Jet spec version, counts, max stack depth, arena bound, CRC-32 of the rest |
| Records | for each record type: field count and field types (already flattened) |
| Inputs | type, default value (constant index or "required"), name offset |
| Host functions | name offset and signature, checked against what the firmware registered |
| Constants | ints, doubles, strings, constant lists such as `['DK', 'SE']` |
| Code | one instruction stream; each step ends by storing into its slot |
| Outputs | slot and name offset |
| Names | strings for input, output and host names |

The code uses the instructions from [the loaded program](#the-loaded-program).
micro-jet runs them directly; the full runtimes would turn them back into
their own evaluation structures when they load a file, which is still much
less work than parsing and type checking.

**Stable op numbers.** The full runtimes number overloads by their position
in `spec/jet.spec.json`, which changes whenever an operator is added. That is
fine for code generated in the same build, but a compiled file must keep
working with the next version of every runtime. So the spec would give each
overload a fixed number that never changes, and new overloads only get new
numbers.

### Verifying a compiled file

Compiled files may arrive over the air, so loading one must reject any file
that could make the evaluator read or write out of bounds, even a hand-crafted one. It
does one linear pass, with no recursion:

* the CRC, the magic, the format version, and the feature flags against what
  this runtime supports;
* every index (constant, input, slot, field, host function, jump target) is
  in range, and jumps only go forward except a loop's own back edge;
* the types: it tracks the type of every stack entry through the code (like
  the JVM or eBPF verifiers), so an `int` can never be used as a list
  pointer. Control flow is structured (forward jumps and nested loops only),
  so this stays a single pass;
* the stack never goes above the declared maximum or below zero.

The CRC catches corruption, not tampering. Signing stays the app's job, the
same way the signed-rules prototype in PR 49 left `verify` to the app.

## Phases (one PR each)

Each phase is useful on its own and passes CI before the next starts.

1. `docs: plan a micro-jet runtime for embedded targets` (this page).
2. `feat(micro): load and evaluate bool and int rules from JSON`:
   `spec/micro.json`, the generator profile, JSON reader, parser, checker,
   lowering, VM, arena, C API, `mj_set_inputs_json`, conformance runner, CI
   job with sanitizers, size report.
3. `feat(micro): doubles and records`.
4. `feat(micro): lists and lambdas` (views, loops, arena bounds).
5. `feat(micro): strings and host functions`.
6. `feat(micro): C++ wrapper` with a `-fno-exceptions` example and the CMake
   package.
7. `test(fuzz): micro-jet loader and evaluator fuzzing`.
8. `feat(micro): mjc --check`, and a "fits micro-jet" check in the sandbox.
9. `feat(micro): dates`, then `sort`, `sort_by` and `distinct`.
10. `docs(micro): language guide and ESP-IDF example`.

The compiled format for every runtime gets its own plan once phase 4 is in,
since by then the instruction set has settled.

## Open questions

1. **Which ESP32s?** The classic ESP32 and the S3 have a single-precision
   FPU, and the C3 and C6 have none, so `double` is done in software on all
   of them. That is correct and fast enough for rules, but worth knowing.
2. **Inputs as JSON or as C values?** The plan has both. If your inputs
   mostly arrive as JSON (over MQTT, say), `mj_set_inputs_json` is the main
   path and the typed setters are the fast one.
3. **Name:** `micro-jet` for the runtime, `mj_` for the C prefix, `mjc` for
   the check tool, `c-micro` for the language pack. Happy to change any of
   these.
