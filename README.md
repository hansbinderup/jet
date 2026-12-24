<div align="center">

<img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%">

[![CI](https://github.com/hansbinderup/jet/actions/workflows/ci.yml/badge.svg)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver&color=22c55e)](https://github.com/hansbinderup/jet/releases)
[![Coverage](https://img.shields.io/endpoint?url=https%3A%2F%2Fhansbinderup.github.io%2Fjet%2Fstats%2Fcoverage-badge.json)](#tested-the-same-everywhere)
[![Fuzzed](https://img.shields.io/endpoint?url=https%3A%2F%2Fhansbinderup.github.io%2Fjet%2Fstats%2Ffuzz-badge.json)](#tested-the-same-everywhere)
[![Sandbox](https://img.shields.io/badge/sandbox-live-22c55e)](https://hansbinderup.github.io/jet/)

<a href="https://hansbinderup.github.io/jet/"><img src="https://img.shields.io/badge/Try%20Jet%20in%20your%20browser-%E2%86%92-22c55e?style=for-the-badge&labelColor=0b1120" alt="Try Jet in your browser" height="36"></a>

[Install](#install) ·
[Using it in your app](#using-it-in-your-app) ·
[Performance](#performance) ·
[micro-jet](#micro-jet-jet-on-microcontrollers) ·
[jet-cli](#command-line-jet-cli) ·
[Language reference](SPEC.md) ·
[Contributing](CONTRIBUTING.md)

</div>

---

Jet (JSON Expression Transpiler) is a small, typed expression language that
lives inside JSON. Rules stay readable for the people who write them, and
every runtime loads the JSON directly: no compile step, no build server.
Jet runs everywhere: in the browser, on servers in JavaScript, Python, C++,
.NET, Rust, Kotlin, Java and Swift, in Android and iOS apps, and on microcontrollers with [micro-jet](#micro-jet-jet-on-microcontrollers),
which needs no malloc. The same rule gives the same answer in all of them.
And it's [blazingly fast](#performance): a rule over 10,000 orders runs in
about 4 ms in C++, and in about 20 ms even in Python.

```json
{
  "jet": "0.1",
  "types":  { "Order": { "price": "double", "qty": "int" } },
  "inputs": { "orders": "list<Order>", "country": "string", "is_member": "bool = false" },
  "steps": {
    "total":       "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship":   "is_member || total >= 500",
    "fee":         "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
}
```

## Why Jet

- **Reads like code, not like a syntax tree.** `total >= 500` instead of `{">=": [{"var": "total"}, 500]}`.
- **Caught at upload, not in the field.** Rules are type-checked when they load, so a typo fails right away with `steps.total, column 12: unknown name 'qty'`.
- **Runs everywhere.** From the browser and the cloud down to an ESP32 or a Cortex-M with [micro-jet](#micro-jet-jet-on-microcontrollers).
- **The same answer everywhere.** Every runtime passes one shared conformance suite.
- **One file per language.** No dependencies, apart from nlohmann/json for C++ and serde_json for Rust.
- **Editor friendly.** `validate()` returns every problem at once, with line, column and a "did you mean" hint.
- **Extensible.** Register your own functions (regex, lookups, HTTP data) with a typed signature.
- **Load once, evaluate many.** Load a rule when it arrives and evaluate it in microseconds on every call. See [how Jet runs](docs/guide/how-jet-runs.md) and the [use cases](docs/guide/use-cases.md).

## Install

| Language | Package | Install | Guide |
|---|---|---|---|
| ![C++](https://img.shields.io/badge/C%2B%2B17-00599C?logo=cplusplus&logoColor=white) | [jet-cpp](https://github.com/hansbinderup/jet/releases/latest) | CMake package `jet::jet` (FetchContent, `find_package`, vcpkg) | [C++ guide](docs/languages/cpp.md) |
| ![JavaScript](https://img.shields.io/badge/JavaScript-F7DF1E?logo=javascript&logoColor=black) | [@jet-lang/runtime](https://www.npmjs.com/package/@jet-lang/runtime) | `npm install @jet-lang/runtime` | [JavaScript guide](docs/languages/javascript.md) |
| ![Python](https://img.shields.io/badge/Python%203.10%2B-3776AB?logo=python&logoColor=white) | [jet-lang-runtime](https://pypi.org/project/jet-lang-runtime/) | `pip install jet-lang-runtime` | [Python guide](docs/languages/python.md) |
| ![.NET](https://img.shields.io/badge/.NET%208%2B-512BD4?logo=dotnet&logoColor=white) | [JetLang.Runtime](https://www.nuget.org/packages/JetLang.Runtime) | `dotnet add package JetLang.Runtime` | [.NET guide](docs/languages/csharp.md) |
| ![Rust](https://img.shields.io/badge/Rust%201.70%2B-000000?logo=rust&logoColor=white) | [jet-lang-runtime](https://crates.io/crates/jet-lang-runtime) | `cargo add jet-lang-runtime` | [Rust guide](docs/languages/rust.md) |
| ![Kotlin](https://img.shields.io/badge/Kotlin%20%7C%20Android%205%2B-7F52FF?logo=kotlin&logoColor=white) | [jet-lang-runtime](https://central.sonatype.com/artifact/io.github.hansbinderup/jet-lang-runtime) | `implementation("io.github.hansbinderup:jet-lang-runtime:<version>")` | [Kotlin guide](docs/languages/kotlin.md) |
| ![Swift](https://img.shields.io/badge/Swift%20%7C%20iOS%2013%2B-F05138?logo=swift&logoColor=white) | [Jet](Package.swift) | `.package(url: "https://github.com/hansbinderup/jet", from: "<version>")` | [Swift guide](docs/languages/swift.md) |
| ![C](https://img.shields.io/badge/C99%20%2F%20C%2B%2B17-A8B9CC?logo=c&logoColor=black) | [jet-micro](https://github.com/hansbinderup/jet/releases/latest) | micro-jet for microcontrollers: a Zephyr module (`west.yml`, `CONFIG_JET_MICRO`), CMake package `microjet::microjet`, or copy `microjet.h` | [micro-jet guide](docs/languages/micro.md) |
| ![Command line](https://img.shields.io/badge/Command%20line-334155?logo=gnubash&logoColor=white) | [jet-cli](tools/jet-cli) | checks rules and compiles them for micro-jet: `cargo install --git https://github.com/hansbinderup/jet jet-cli`, or `nix run github:hansbinderup/jet` | [jet-cli guide](docs/tools/jet-cli.md) |

Downloads:
[![npm](https://img.shields.io/npm/d18m/@jet-lang/runtime?label=npm&color=334155)](https://www.npmjs.com/package/@jet-lang/runtime)
[![PyPI](https://img.shields.io/pepy/dt/jet-lang-runtime?label=PyPI&color=334155)](https://pypi.org/project/jet-lang-runtime/)
[![NuGet](https://img.shields.io/nuget/dt/JetLang.Runtime?label=NuGet&color=334155)](https://www.nuget.org/packages/JetLang.Runtime)
[![crates.io](https://img.shields.io/crates/d/jet-lang-runtime?label=crates.io&color=334155)](https://crates.io/crates/jet-lang-runtime)
[![GitHub releases](https://img.shields.io/github/downloads/hansbinderup/jet/total?label=GitHub%20releases&color=334155)](https://github.com/hansbinderup/jet/releases)

## Using it in your app

Load a rule once, then evaluate it as often as you like. The
[docs](https://hansbinderup.github.io/jet/#docs/how-jet-runs) explain how an
app loads, caches and evaluates rules, and
[Use in your app](https://hansbinderup.github.io/jet/#use) has complete
programs for every language. Each language guide covers errors, validation,
your own functions and how types map to JSON.

## What's in the language

| | |
|---|---|
| **Types** | `bool`, `int`, `double`, `string`, `list<T>`, your own records, and `json` for untyped data |
| **Logic** | `if … then … else`, `c ? a : b`, `&&`, `\|\|`, `!`, `in`, `??` fallback for missing data |
| **Arithmetic** | `+ - * / %`, comparisons, list `+` |
| **Lists** | `map`, `filter`, `all`, `any`, `count`, `sum`, `avg`, `min`, `max`, `size`, `first`, `last`, `take`, `skip`, `sort`, `sort_by`, `reverse`, `distinct`, `join`, indexing, lambdas `x => …` |
| **Strings** | `length`, `upper`, `lower`, `trim`, `contains`, `starts_with`, `ends_with`, `index_of`, `substring`, `replace`, `split`, `+` |
| **Math** | `abs`, `min`, `max`, `clamp`, `floor`, `ceil`, `round`, `round(x, n)`, `pow`, `sqrt` |
| **Dates** | `time('2026-12-18T09:30Z')`, `date`, `datetime`, `year` … `weekday`, `add_days`, `add_months`, `days_between` |
| **Conversions** | `int()`, `double()`, `string()` |
| **json** | `j.key`, `j[0]`, `get`, `has`, `keys`, `is_null`, `as_int()` and friends |
| **Your functions** | Typed host functions, e.g. `email.matches('^.+@')` |

Every function works both ways: `max(a, b)` or `a.max(b)`. Steps can refer to
each other in any order. The [language reference](SPEC.md) has the details.

## Tested the same everywhere

Every runtime has to pass the same [conformance cases](conformance/cases), and
the coverage badge at the top is how much of the runtimes' code those tests run.
Each runtime is also [fuzzed](fuzz/README.md) with random rules and inputs on
every pull request, and for hours at a time in longer runs; the badge adds up
every input so far. The numbers per runtime:
[coverage](https://hansbinderup.github.io/jet/stats/coverage.json),
[fuzzing](https://hansbinderup.github.io/jet/stats/fuzz.json).

## Performance

Every runtime runs the same rules from [`bench/cases`](bench/cases), checked
against the same expected outputs. The chart shows the hot path: evaluating
a rule that is already loaded. micro-jet is built for a different job, so it
has [its own numbers](#micro-jet-performance) below.

<!-- bench:start -->
<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->

<img src="docs/assets/benchmarks.svg" alt="Bar chart of evaluate time per Jet runtime for each benchmark case. The numbers are in the tables below." width="100%">

<details>
<summary><b>All numbers</b>: evaluate, load and memory</summary>

Median time per run on a GitHub Actions runner (ubuntu-latest), 2026-12-24. Fastest in **bold**.

**Evaluate**: run a loaded rule on parsed inputs (the hot path).

| Case | C++ | Rust | C# | Kotlin | Swift | JavaScript | Python |
|---|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 1.10 µs | 1.45 µs | 3.00 µs | **419 ns** | 1.83 µs | 1.60 µs | 7.89 µs |
| `checkout` | 5.52 µs | 7.08 µs | 14.5 µs | **1.84 µs** | 9.17 µs | 6.28 µs | 34.2 µs |
| `orders-10k` | 5.93 ms | 7.60 ms | 16.9 ms | **2.46 ms** | 11.9 ms | 11.0 ms | 37.2 ms |
| `top-sellers-10k` | 4.50 ms | 4.87 ms | 11.0 ms | **1.77 ms** | 7.25 ms | 7.74 ms | 19.3 ms |

**Load**: parse the rule's JSON text and type check it.

| Case | C++ | Rust | C# | Kotlin | Swift | JavaScript | Python |
|---|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 31.6 µs | 31.0 µs | 31.4 µs | **10.9 µs** | 71.7 µs | 292 µs | 397 µs |
| `checkout` | 107 µs | 106 µs | 375 µs | **30.4 µs** | 220 µs | 653 µs | 1.28 ms |
| `orders-10k` | 60.5 µs | 68.9 µs | 56.4 µs | **22.0 µs** | 119 µs | 449 µs | 762 µs |
| `top-sellers-10k` | 45.1 µs | 55.6 µs | 42.9 µs | **18.4 µs** | 101 µs | 383 µs | 590 µs |

**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc).

| Case | C++ | Rust | C# | Kotlin | Python |
|---|---:|---:|---:|---:|---:|
| `shipping` | 1016 B peak · 18 allocs | 964 B peak · 15 allocs | 3.77 KiB allocated | 808 B allocated | 2.15 KiB peak |
| `checkout` | 4.06 KiB peak · 42 allocs | 4.25 KiB peak · 62 allocs | 16.1 KiB allocated | 2.08 KiB allocated | 4.35 KiB peak |
| `orders-10k` | 3.6 MiB peak · 20,045 allocs | 3.27 MiB peak · 20,065 allocs | 11.7 MiB allocated | 1.43 MiB allocated | 2.45 MiB peak |
| `top-sellers-10k` | 3.51 MiB peak · 20,071 allocs | 3.37 MiB peak · 28,432 allocs | 7 MiB allocated | 1.61 MiB allocated | 2.99 MiB peak |

</details>

<!-- bench:end -->

To measure on your own machine, or to compare two commits, see
[bench/README.md](bench/README.md).

## micro-jet: Jet on microcontrollers

micro-jet runs the same `.jet.json` rules on devices such as the ESP32 and
Cortex-M chips, and gives the same answers: it passes the shared conformance
suite. It is a separate runtime because firmware needs different things from
a server.

| | Jet runtimes | micro-jet |
|---|---|---|
| **Runs on** | browsers and servers: C++, JavaScript, Python, .NET, Rust, Kotlin and Swift (and Android and iOS apps) | microcontrollers: C99, with a C++17 layer |
| **Memory** | the language's own heap | no malloc: one buffer you own, or a pool you choose |
| **Language** | all of Jet | all of Jet except the `json` type; leave out more to save flash |
| **Inputs and outputs** | JSON | JSON, or typed setters and getters with no parsing at all |
| **Loads rules as** | JSON | JSON, or [bytecode](docs/languages/bytecode.md) compiled ahead of time: no parser on the device |
| **Fits in** | a package from your language's registry | 16 to 84 KB of flash, a Zephyr module configured with Kconfig |

A rule that needs something a build leaves out fails to load with the code
`unsupported`, so a device never runs a rule differently from the server.

```c
#include <microjet/microjet.h>

static unsigned char buf[4096];   // the program, and room to load and run it
microjet_program prog;
microjet_problem problem;
if (microjet_load_json(&prog, text, len, buf, sizeof buf, &problem) != MICROJET_OK) { /* keep the old rule */ }

microjet_run run;
microjet_begin(&run, &prog);
microjet_set_double(&run, microjet_input_index(&prog, "temp"), 21.5);
if (microjet_eval(&run) == MICROJET_OK) {
    int64_t fan;
    microjet_get_int(&run, microjet_output_index(&prog, "fan"), &fan);
}
```

A rule reaches the device in one of two ways. The device can take the JSON as
it is and check it itself, or the rule can be compiled ahead of time to
[bytecode](docs/languages/bytecode.md), with [`jet-cli`](#command-line-jet-cli),
`to_bytecode` in any runtime or [in your browser](https://hansbinderup.github.io/jet/#micro/bytecode).
Bytecode loads 50 to 150 times faster, in a build that needs half the flash.

<img src="docs/assets/micro-bytecode.svg" alt="Two ways onto the device: send the rule's JSON as it is, and micro-jet parses and type checks it on the device; or compile it ahead of time with jet-cli, to_bytecode or in the browser, and the device only loads and evaluates it, in half the flash." width="100%">

Install it as a Zephyr module (`west.yml`, `CONFIG_JET_MICRO`), as the CMake
package `microjet::microjet`, or copy `microjet.h`. The
[micro-jet guide](docs/languages/micro.md) covers memory, features, host
functions and the C++ layer.

### Flash

A device can load rules as JSON, as [bytecode](docs/languages/bytecode.md)
compiled ahead of time with `jet-cli`, or both. Its own code at `-Os`,
measured in CI by [`scripts/micro-size.sh`](scripts/micro-size.sh). It has no
static data: all the RAM it uses is the buffers you pass in.

**Loads JSON.** The device takes the rule exactly as the server keeps it, and
checks it itself: a bad rule fails with its path, line and column. Nothing
needs compiling, and any Jet version the build supports loads.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 68 KB | 57 KB | 38 KB | 34 KB |
| Cortex-M4F | 71 KB | 60 KB | 40 KB | 36 KB |
| RISC-V rv32imc (ESP32-C3) | 78 KB | 65 KB | 44 KB | 39 KB |

**Loads bytecode.** The parser and type checker stay on the server, so the
build is half the size, a rule loads 50 to 150 times faster, and loading needs
less than half the memory. The rule is checked when it's compiled, and has to
be compiled for the micro-jet release the device runs. A checksum catches
bytecode damaged on the way; a device that takes bytecode from a source it
doesn't trust can also verify it as it loads, for about 5 KB more.

| Target | Full | Numeric | Minimal | Minimal without error strings |
|---|---:|---:|---:|---:|
| Cortex-M0+ | 34 KB | 25 KB | 18 KB | 16 KB |
| Cortex-M4F | 35 KB | 26 KB | 19 KB | 17 KB |
| RISC-V rv32imc (ESP32-C3) | 39 KB | 29 KB | 20 KB | 18 KB |

A build that loads both costs about 7 KB more than JSON alone. The full preset
loads both by default; the others load JSON.

### micro-jet performance

The same rules as above, on the same runner. Its evaluate time is not
comparable to the Jet runtimes': their inputs arrive as parsed JSON, while a
micro-jet run already has its inputs set. *JSON round* is closer to what they
measure, and harder on micro-jet: it reads the inputs from JSON text,
evaluates and writes the outputs.

<!-- bench-micro:start -->
<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->

<img src="docs/assets/benchmarks-micro.svg" alt="micro-jet's evaluate, JSON round and load time (from JSON and from bytecode), and the arena a run needs, for each benchmark case. The numbers are in the table below." width="100%">

<details>
<summary><b>All numbers</b>: time and buffers</summary>

Median time per run on a GitHub Actions runner (ubuntu-latest), 2026-12-24.

**Evaluate**: a run whose inputs are already set (micro-jet has no JSON document type; [what is measured](bench/README.md#what-is-measured)). **JSON round**: start a run, read the inputs from JSON text, evaluate and write the outputs as JSON. **Load**: parse the rule's JSON text and type check it, or load the same rule as [bytecode](docs/languages/bytecode.md) compiled ahead of time. **Arena per run** and **load buffer**: the smallest buffers that work, found by trying sizes. micro-jet makes no allocations.

| Case | Evaluate | JSON round | Load from JSON | Load from bytecode | Arena per run | Load buffer | Bytecode load buffer |
|---|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 192 ns | 2.16 µs | 17.9 µs | 4.06 µs | 368 B | 1.75 KiB | 783 B |
| `checkout` | 1.02 µs | 24.0 µs | 66.4 µs | 11.7 µs | 1.25 KiB | 3.61 KiB | 1.55 KiB |
| `orders-10k` | 1.53 ms | 15.4 ms | 44.6 µs | 6.39 µs | 830 KiB | 2.41 KiB | 1.04 KiB |
| `top-sellers-10k` | 785 µs | 14.6 ms | 45.7 µs | 4.80 µs | 977 KiB | 2.1 KiB | 873 B |

</details>

<!-- bench-micro:end -->

## Command line: jet-cli

`jet-cli` checks rules and compiles them to bytecode for micro-jet, with the
same problems, lines and columns as every runtime. Describe a device once in
`jet.target.json` (its preset, features and host functions), and it checks
every rule against that device, builds them all, and writes the device's
configuration, so the firmware and the compiler can't disagree.

```sh
cargo install --git https://github.com/hansbinderup/jet jet-cli   # or: nix profile install github:hansbinderup/jet

jet-cli compile shipping.jet.json      # one rule: writes shipping.jetb
jet-cli validate                       # every rule in jet.target.json, for that device
jet-cli build                          # every rule in jet.target.json, to bytecode
jet-cli config-header > jet_config.h   # the device's MICROJET_* flags
```

The [jet-cli guide](docs/tools/jet-cli.md) has every command, the target file
and a CI step.

## Try it in your browser

The **[Jet sandbox](https://hansbinderup.github.io/jet/)** runs Jet in your
browser. Pick an example, edit the rule or its inputs, and the outputs update
as you type.

## Writing rules with AI

The repository ships a [Claude Code](https://claude.com/claude-code) skill,
[`jet-rules`](.claude/skills/jet-rules/SKILL.md), that turns a description in
words into a checked Jet rule. Open the repository in Claude Code and ask,
e.g. "write a Jet rule that gives free shipping to members or orders over
500". Other assistants can read the same `SKILL.md` as instructions.

## Contributing

The runtimes are generated from one spec, so adding an operator or a language
stays small. [CONTRIBUTING.md](CONTRIBUTING.md) covers the setup, the tests
and how releases work.

## License

[MIT](LICENSE)
