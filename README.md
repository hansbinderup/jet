<div align="center">

<a href="https://hansbinderup.github.io/jet/"><img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%"></a>

**[Try it in your browser](https://hansbinderup.github.io/jet/#sandbox)** ·
[Install](#install) ·
[Docs](https://hansbinderup.github.io/jet/#docs/introduction) ·
[Language reference](SPEC.md) ·
[Performance](#performance) ·
[micro-jet](#micro-jet-jet-on-microcontrollers)

[![CI](https://img.shields.io/github/actions/workflow/status/hansbinderup/jet/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver&style=flat-square&label=release&color=334155)](https://github.com/hansbinderup/jet/releases)
[![License: MIT](https://img.shields.io/github/license/hansbinderup/jet?style=flat-square&label=license&color=334155)](LICENSE)
[![Dependencies: none](https://img.shields.io/badge/dependencies-none-334155?style=flat-square)](#install)

</div>

Jet is a small, typed expression language that lives inside JSON. Write a rule
once, send it to any app, and get the same answer in the browser, on a server,
on a phone and on a microcontroller. There is no compile step, the runtimes have
no dependencies, and it's [blazingly fast](#performance).

```json
{
  "jet": "1",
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

Two items at 120 and one at 45.5, sent to Denmark, give `{ "fee": 39, "total": 285.5 }`.
[Change the rule and see what happens](https://hansbinderup.github.io/jet/#shipping-fee).

<a href="#tested-the-same-everywhere">
  <picture>
    <source media="(max-width: 600px)" srcset="https://hansbinderup.github.io/jet/stats/card-narrow.svg">
    <img src="https://hansbinderup.github.io/jet/stats/card.svg" alt="Jet in numbers: runtimes, conformance tests, line coverage and inputs fuzzed" width="100%">
  </picture>
</a>

## Why Jet

- **Reads like code.** `total >= 500` means what it says, and named steps keep long rules easy to follow.
- **Mistakes are caught at upload, not in the field.** Rules are type-checked when they load: `steps.total, column 12: unknown name 'qty'`.
- **Made for editors.** `validate()` returns every problem at once, with its line, column and a "did you mean" hint.
- **Yours to extend.** Register your own functions, such as lookups or HTTP data, with a typed signature.
- **Small to add.** One file per language, with no dependencies beyond what the language ships with.

## Install

| Language | Install | Package | Downloads |
|---|---|---|---:|
| [JavaScript](docs/languages/javascript.md) | `npm install @jet-lang/runtime` | [npm](https://www.npmjs.com/package/@jet-lang/runtime) | [![npm downloads](https://img.shields.io/npm/d18m/@jet-lang/runtime?label=&style=flat-square&color=334155)](https://www.npmjs.com/package/@jet-lang/runtime) |
| [Python](docs/languages/python.md) 3.10+ | `pip install jet-lang-runtime` | [PyPI](https://pypi.org/project/jet-lang-runtime/) | [![PyPI downloads](https://img.shields.io/pepy/dt/jet-lang-runtime?label=&style=flat-square&color=334155)](https://pypi.org/project/jet-lang-runtime/) |
| [.NET](docs/languages/csharp.md) 8+ | `dotnet add package JetLang.Runtime` | [NuGet](https://www.nuget.org/packages/JetLang.Runtime) | [![NuGet downloads](https://img.shields.io/nuget/dt/JetLang.Runtime?label=&style=flat-square&color=334155)](https://www.nuget.org/packages/JetLang.Runtime) |
| [Rust](docs/languages/rust.md) 1.70+ | `cargo add jet-lang-runtime` | [crates.io](https://crates.io/crates/jet-lang-runtime) | [![crates.io downloads](https://img.shields.io/crates/d/jet-lang-runtime?label=&style=flat-square&color=334155)](https://crates.io/crates/jet-lang-runtime) |
| [Kotlin and Java](docs/languages/kotlin.md), Android 5+ | `io.github.hansbinderup:jet-lang-runtime` | [Maven Central](https://central.sonatype.com/artifact/io.github.hansbinderup/jet-lang-runtime) | |
| [Swift](docs/languages/swift.md), iOS 13+ | `https://github.com/hansbinderup/jet` | [Swift package](Package.swift) | |
| [Dart and Flutter](docs/languages/dart.md), Flutter 3.10+ | `flutter pub add jet_lang_runtime` | [pub.dev](https://pub.dev/packages/jet_lang_runtime) | [![pub.dev downloads, last 30 days](https://img.shields.io/pub/dm/jet_lang_runtime?label=&style=flat-square&color=334155)](https://pub.dev/packages/jet_lang_runtime) |
| [C++17](docs/languages/cpp.md) | CMake `jet::jet`, or vcpkg | [Release](https://github.com/hansbinderup/jet/releases/latest) | |
| [C99](docs/languages/micro.md), microcontrollers | Zephyr module, CMake `microjet::microjet`, or one header | [Release](https://github.com/hansbinderup/jet/releases/latest) | |

Files from the GitHub releases, C++ and C included, have been downloaded
[![GitHub release downloads](https://img.shields.io/github/downloads/hansbinderup/jet/total?label=&style=flat-square&color=334155)](https://github.com/hansbinderup/jet/releases) times.
The pub.dev count covers the last 30 days; Maven Central and Swift packages have no public count.

Then load a rule once, and evaluate it as often as you like.
[Use in your app](https://hansbinderup.github.io/jet/#use) has complete programs for every language,
[How Jet runs](docs/guide/how-jet-runs.md) covers loading and caching, and
[Use cases](docs/guide/use-cases.md) shows where Jet fits. To see a rule drive an app, edit the one in the
[Flutter demo](https://hansbinderup.github.io/jet/flutter/) ([code](examples/flutter)).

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

Median time per run on a GitHub Actions runner (ubuntu-latest), 2026-12-27. Fastest in **bold**.

**Evaluate**: run a loaded rule on parsed inputs (the hot path).

| Case | C++ | Rust | C# | Kotlin | Swift | Dart | JavaScript | Python |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 367 ns | 496 ns | 2.04 µs | **275 ns** | 1.43 µs | 481 ns | 1.03 µs | 5.33 µs |
| `checkout` | 1.78 µs | 2.64 µs | 11.8 µs | **1.28 µs** | 7.78 µs | 2.70 µs | 4.49 µs | 21.3 µs |
| `orders-10k` | 1.83 ms | 2.77 ms | 12.7 ms | **1.72 ms** | 11.6 ms | 2.88 ms | 7.69 ms | 23.8 ms |
| `top-sellers-10k` | **1.25 ms** | 1.98 ms | 8.28 ms | 1.41 ms | 6.03 ms | 3.83 ms | 5.22 ms | 12.7 ms |

**Load**: parse the rule's JSON text and type check it.

| Case | C++ | Rust | C# | Kotlin | Swift | Dart | JavaScript | Python |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 14.3 µs | 8.53 µs | 22.0 µs | **6.99 µs** | 55.6 µs | 16.8 µs | 228 µs | 259 µs |
| `checkout` | 53.6 µs | 26.5 µs | 232 µs | **19.9 µs** | 157 µs | 52.2 µs | 446 µs | 804 µs |
| `orders-10k` | 28.6 µs | 17.0 µs | 40.3 µs | **14.3 µs** | 87.2 µs | 33.1 µs | 301 µs | 468 µs |
| `top-sellers-10k` | 23.2 µs | 12.5 µs | 31.4 µs | **12.2 µs** | 73.4 µs | 26.4 µs | 272 µs | 373 µs |

**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc).

| Case | C++ | Rust | C# | Kotlin | Python |
|---|---:|---:|---:|---:|---:|
| `shipping` | 264 B peak · 3 allocs | 848 B peak · 6 allocs | 3.77 KiB allocated | 808 B allocated | 2.15 KiB peak |
| `checkout` | 2.31 KiB peak · 8 allocs | 2.69 KiB peak · 11 allocs | 16.1 KiB allocated | 2.08 KiB allocated | 4.35 KiB peak |
| `orders-10k` | 1.22 MiB peak · 9 allocs | 1.6 MiB peak · 13 allocs | 11.7 MiB allocated | 1.43 MiB allocated | 2.45 MiB peak |
| `top-sellers-10k` | 1.43 MiB peak · 53 allocs | 2.13 MiB peak · 56 allocs | 7 MiB allocated | 1.61 MiB allocated | 2.99 MiB peak |

</details>

<!-- bench:end -->

To measure on your own machine, or to compare two commits, see
[bench/README.md](bench/README.md).

## Tested the same everywhere

Every runtime has to pass the same [conformance cases](conformance/cases), and
is [fuzzed](fuzz/README.md) with random rules and inputs on every pull request
and for hours at a time in longer runs. The numbers at the top are updated with
every change to main; here they are per runtime:
[coverage](https://hansbinderup.github.io/jet/stats/coverage.json) and
[fuzzing](https://hansbinderup.github.io/jet/stats/fuzz.json).

## micro-jet: Jet on microcontrollers

micro-jet runs the same `.jet.json` rules on devices such as the ESP32 and
Cortex-M chips, and gives the same answers. It is a separate runtime because
firmware needs different things from a server.

| | Jet runtimes | micro-jet |
|---|---|---|
| **Runs on** | browsers and servers: C++, JavaScript, Python, .NET, Rust, Kotlin, Swift and Dart (and Android, iOS and Flutter apps) | microcontrollers: C99, with a C++17 layer |
| **Memory** | the language's own heap | no malloc: one buffer you own, or a pool you choose |
| **Language** | all of Jet | all of Jet except the `json` type; leave out more to save flash |
| **Inputs and outputs** | JSON | JSON, or typed setters and getters with no parsing at all |
| **Loads rules as** | JSON | JSON, or [bytecode](docs/languages/bytecode.md) compiled ahead of time: no parser on the device |
| **Fits in** | a package from your language's registry | 16 to 84 KB of flash, a Zephyr module configured with Kconfig |

A rule that needs something a build leaves out fails to load with the code
`unsupported`, so a device never runs a rule differently from the server.

A device can load the JSON as it is, or [bytecode](docs/languages/bytecode.md)
compiled ahead of time with [`jet-cli`](#command-line-jet-cli), `to_bytecode` in
any runtime or [in your browser](https://hansbinderup.github.io/jet/#micro/bytecode).
Bytecode loads 4 to 10 times faster, in a build that needs half the flash.

<img src="docs/assets/micro-bytecode.svg" alt="Two ways onto the device: send the rule's JSON as it is, and micro-jet parses and type checks it on the device; or compile it ahead of time with jet-cli, to_bytecode or in the browser, and the device only loads and evaluates it, in half the flash." width="100%">

The [micro-jet guide](docs/languages/micro.md) covers installing, memory and
host functions, and has the [flash size](docs/languages/micro.md#size) of every
preset on each target.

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

Median time per run on a GitHub Actions runner (ubuntu-latest), 2026-12-27.

**Evaluate**: a run whose inputs are already set (micro-jet has no JSON document type; [what is measured](bench/README.md#what-is-measured)). **JSON round**: start a run, read the inputs from JSON text, evaluate and write the outputs as JSON. **Load**: parse the rule's JSON text and type check it, or load the same rule as [bytecode](docs/languages/bytecode.md) compiled ahead of time. **Arena per run** and **load buffer**: the smallest buffers that work, found by trying sizes. micro-jet makes no allocations.

| Case | Evaluate | JSON round | Load from JSON | Load from bytecode | Arena per run | Load buffer | Bytecode load buffer |
|---|---:|---:|---:|---:|---:|---:|---:|
| `shipping` | 105 ns | 1.38 µs | 12.3 µs | 3.41 µs | 368 B | 1.75 KiB | 783 B |
| `checkout` | 564 ns | 17.0 µs | 48.6 µs | 9.90 µs | 1.25 KiB | 3.61 KiB | 1.55 KiB |
| `orders-10k` | 854 µs | 10.7 ms | 29.2 µs | 5.39 µs | 830 KiB | 2.41 KiB | 1.04 KiB |
| `top-sellers-10k` | 465 µs | 10.4 ms | 27.1 µs | 4.04 µs | 977 KiB | 2.1 KiB | 873 B |

</details>

<!-- bench-micro:end -->

## Command line: jet-cli

`jet-cli` runs rules, tests them against saved examples in CI, and checks them
with the same problems, lines and columns as every runtime. It also compiles
them to bytecode for micro-jet. Describe a device once in
`jet.target.json` (its preset, features and host functions), and it checks
every rule against that device, builds them all, and writes the device's
configuration, so the firmware and the compiler can't disagree.

It has the same version as the runtimes. Install the latest release on Linux or macOS (for
Windows, see [Install](docs/tools/jet-cli.md#install)):

```sh
curl -fsSL https://hansbinderup.github.io/jet/install.sh | sh

jet-cli run shipping.jet.json in.json  # one rule: prints its outputs
jet-cli test                           # every rule, against its saved examples
jet-cli compile shipping.jet.json      # one rule: writes shipping.jetb
jet-cli validate                       # every rule in jet.target.json, for that device
jet-cli build                          # every rule in jet.target.json, to bytecode
jet-cli config-header > jet_config.h   # the device's MICROJET_* flags
```

The [jet-cli guide](docs/tools/jet-cli.md) has every command, the target file
and a CI step.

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
