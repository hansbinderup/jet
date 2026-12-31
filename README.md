<div align="center">

<a href="https://hansbinderup.github.io/jet/"><img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%"></a>

**[Try it in your browser](https://hansbinderup.github.io/jet/#sandbox)** ·
[Install](#install) ·
[Docs](https://hansbinderup.github.io/jet/#docs/introduction) ·
[Reference](https://hansbinderup.github.io/jet/#reference) ·
[Performance](#performance) ·
[Working on Jet](#working-on-jet)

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

Rules are type-checked when they load, so a mistake is caught at upload and not
in the field: `steps.total, column 12: unknown name 'qty'`. Register your own
functions when a rule needs a lookup or other data.

## Install

| Language | Install | Package | Downloads |
|---|---|---|---:|
| [JavaScript](https://hansbinderup.github.io/jet/#docs/javascript) | `npm install @jet-lang/runtime` | [npm](https://www.npmjs.com/package/@jet-lang/runtime) | [![npm downloads](https://img.shields.io/npm/d18m/@jet-lang/runtime?label=&style=flat-square&color=334155)](https://www.npmjs.com/package/@jet-lang/runtime) |
| [Python](https://hansbinderup.github.io/jet/#docs/python) 3.10+ | `pip install jet-lang-runtime` | [PyPI](https://pypi.org/project/jet-lang-runtime/) | [![PyPI downloads](https://img.shields.io/pepy/dt/jet-lang-runtime?label=&style=flat-square&color=334155)](https://pypi.org/project/jet-lang-runtime/) |
| [.NET](https://hansbinderup.github.io/jet/#docs/dotnet) 8+ | `dotnet add package JetLang.Runtime` | [NuGet](https://www.nuget.org/packages/JetLang.Runtime) | [![NuGet downloads](https://img.shields.io/nuget/dt/JetLang.Runtime?label=&style=flat-square&color=334155)](https://www.nuget.org/packages/JetLang.Runtime) |
| [Rust](https://hansbinderup.github.io/jet/#docs/rust) 1.70+ | `cargo add jet-lang-runtime` | [crates.io](https://crates.io/crates/jet-lang-runtime) | [![crates.io downloads](https://img.shields.io/crates/d/jet-lang-runtime?label=&style=flat-square&color=334155)](https://crates.io/crates/jet-lang-runtime) |
| [Kotlin and Java](https://hansbinderup.github.io/jet/#docs/kotlin), Android 5+ | `io.github.hansbinderup:jet-lang-runtime` | [Maven Central](https://central.sonatype.com/artifact/io.github.hansbinderup/jet-lang-runtime) | |
| [Swift](https://hansbinderup.github.io/jet/#docs/swift), iOS 13+ | `https://github.com/hansbinderup/jet` | [Swift package](Package.swift) | |
| [Dart and Flutter](https://hansbinderup.github.io/jet/#docs/dart), Flutter 3.10+ | `flutter pub add jet_lang_runtime` | [pub.dev](https://pub.dev/packages/jet_lang_runtime) | [![pub.dev downloads, last 30 days](https://img.shields.io/pub/dm/jet_lang_runtime?label=&style=flat-square&color=334155)](https://pub.dev/packages/jet_lang_runtime) |
| [C++17](https://hansbinderup.github.io/jet/#docs/cpp) | CMake `jet::jet`, or vcpkg | [Release](https://github.com/hansbinderup/jet/releases/latest) | |
| [C99](https://hansbinderup.github.io/jet/#docs/micro), microcontrollers | Zephyr module, CMake `microjet::microjet`, or one header | [Release](https://github.com/hansbinderup/jet/releases/latest) | |

Files from the GitHub releases, C++ and C included, have been downloaded
[![GitHub release downloads](https://img.shields.io/github/downloads/hansbinderup/jet/total?label=&style=flat-square&color=334155)](https://github.com/hansbinderup/jet/releases) times.
The pub.dev count covers the last 30 days; Maven Central and Swift packages have no public count.

## Docs

| | |
|---|---|
| [Your first rule](https://hansbinderup.github.io/jet/#docs/first-rule) | Inputs, steps, lists and errors, one at a time |
| [Use in your app](https://hansbinderup.github.io/jet/#use) | Complete programs for every language |
| [How Jet runs](https://hansbinderup.github.io/jet/#docs/how-jet-runs) | Loading, caching and threads |
| [Reference](https://hansbinderup.github.io/jet/#reference) | Every operator and function, with examples |
| [micro-jet](https://hansbinderup.github.io/jet/#micro) | The same rules on microcontrollers, with no malloc |
| [jet-cli](https://hansbinderup.github.io/jet/#docs/jet-cli) | Run, test and compile rules from the command line and in CI |
| [Writing rules with AI](https://hansbinderup.github.io/jet/#docs/writing-with-ai) | A skill that turns a description into a checked rule |
| [Flutter demo](https://hansbinderup.github.io/jet/flutter/) | Edit a rule and watch an app follow it ([code](examples/flutter)) |

## Performance

Time to evaluate a rule that is already loaded, for the same rules in every runtime:

<img src="docs/assets/benchmarks.svg" alt="Bar chart of evaluate time per Jet runtime for each benchmark case. The numbers are on the Performance page." width="100%">

The [Performance page](https://hansbinderup.github.io/jet/dev/#docs/performance) has all the numbers: evaluate, load
and memory, and micro-jet's own.

## Tested the same everywhere

Every runtime passes the same [conformance cases](conformance/cases), and is
fuzzed with random rules and inputs on every pull request and in longer runs.
The numbers at the top follow main; per runtime they are in
[coverage](https://hansbinderup.github.io/jet/stats/coverage.json) and [fuzzing](https://hansbinderup.github.io/jet/stats/fuzz.json).

## Working on Jet

The runtimes are generated from one spec, so adding an operator or a language
stays small.

| | |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | Setup, tests, adding an operator or a language, releases |
| [SPEC.md](SPEC.md) | The exact rules of the language |
| [conformance](conformance/README.md) | The cases every runtime must pass |
| [fuzz](fuzz/README.md) | The fuzzers, and how to run them |
| [bench](bench/README.md) | The benchmarks, and how to compare two commits |
| [demo](demo/README.md) | The docs site and the sandbox |
| [editor](editor/README.md) | Code completion for editors |

## License

[MIT](LICENSE)
