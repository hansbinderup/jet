<div align="center">

<img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%">

[![CI](https://github.com/hansbinderup/jet/actions/workflows/ci.yml/badge.svg)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver&color=22c55e)](https://github.com/hansbinderup/jet/releases)
[![Sandbox](https://img.shields.io/badge/sandbox-live-22c55e)](https://hansbinderup.github.io/jet/)

<a href="https://hansbinderup.github.io/jet/"><img src="https://img.shields.io/badge/Try%20Jet%20in%20your%20browser-%E2%86%92-22c55e?style=for-the-badge&labelColor=0b1120" alt="Try Jet in your browser" height="36"></a>

[Install](#install) ·
[Using it in your app](#using-it-in-your-app) ·
[Performance](#performance) ·
[Language reference](SPEC.md) ·
[Contributing](CONTRIBUTING.md)

</div>

---

Jet (JSON Expression Transpiler) is a small, typed expression language that
lives inside JSON. Rules stay readable for the people who write them, and
every runtime loads the JSON directly: no compile step, no build server.
Jet runs everywhere: in the browser, on servers in JavaScript, Python, C++,
.NET and Rust, and on microcontrollers with [micro-jet](docs/languages/micro.md),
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
- **Runs everywhere.** From the browser and the cloud down to an ESP32 or a Cortex-M: micro-jet fits in 35 to 70 KB of flash, in one buffer you own or a pool you choose, and is a Zephyr module configured with Kconfig.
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
| ![C](https://img.shields.io/badge/C99%20%2F%20C%2B%2B17-A8B9CC?logo=c&logoColor=black) | [jet-micro](https://github.com/hansbinderup/jet/releases/latest) | micro-jet for microcontrollers: a Zephyr module (`west.yml`, `CONFIG_JET_MICRO`), CMake package `microjet::microjet`, or copy `microjet.h` | [micro-jet guide](docs/languages/micro.md) |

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

## Performance

Every runtime runs the same rules from [`bench/cases`](bench/cases), checked
against the same expected outputs. The chart shows the hot path: evaluating
a rule that is already loaded.

<!-- bench:start -->
<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->

<img src="docs/assets/benchmarks.svg" alt="Bar chart of evaluate time per runtime for each benchmark case. The numbers are in the tables below." width="100%">

<details>
<summary><b>All numbers</b>: evaluate, load and memory</summary>

Median time per run on a GitHub Actions runner (ubuntu-latest), 2026-12-21. Fastest in **bold**.

**Evaluate**: run a loaded rule on parsed inputs (the hot path). micro-jet has no JSON document type, so its inputs are already set on a run ([what is measured](bench/README.md#what-is-measured)).

| Case | C++ | Rust | C# | JavaScript | Python | micro-jet |
|---|---:|---:|---:|---:|---:|---:|
| `shipping` | 838 ns | 1.17 µs | 2.40 µs | 1.22 µs | 5.84 µs | **138 ns** |
| `checkout` | 4.12 µs | 5.69 µs | 11.4 µs | 5.10 µs | 24.3 µs | **746 ns** |
| `orders-10k` | 4.80 ms | 5.90 ms | 12.7 ms | 7.86 ms | 29.7 ms | **1.18 ms** |
| `top-sellers-10k` | 3.59 ms | 3.71 ms | 8.80 ms | 5.72 ms | 15.0 ms | **584 µs** |

**Load**: parse the rule's JSON text and type check it.

| Case | C++ | Rust | C# | JavaScript | Python | micro-jet |
|---|---:|---:|---:|---:|---:|---:|
| `shipping` | 22.1 µs | 23.1 µs | 23.0 µs | 226 µs | 277 µs | **14.0 µs** |
| `checkout` | 72.8 µs | 76.7 µs | 307 µs | 493 µs | 911 µs | **51.6 µs** |
| `orders-10k` | 41.9 µs | 52.9 µs | 42.6 µs | 324 µs | 536 µs | **34.2 µs** |
| `top-sellers-10k` | **31.9 µs** | 40.8 µs | 33.5 µs | 270 µs | 426 µs | 34.9 µs |

**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc; micro-jet never allocates, and its peak is the smallest arena that works).

| Case | C++ | Rust | C# | Python | micro-jet |
|---|---:|---:|---:|---:|---:|
| `shipping` | 1016 B peak · 18 allocs | 964 B peak · 15 allocs | 3.77 KiB allocated | 2.15 KiB peak | 368 B peak · 0 allocs |
| `checkout` | 4.06 KiB peak · 42 allocs | 4.25 KiB peak · 62 allocs | 16.1 KiB allocated | 4.35 KiB peak | 1.25 KiB peak · 0 allocs |
| `orders-10k` | 3.6 MiB peak · 20,045 allocs | 3.27 MiB peak · 20,065 allocs | 11.7 MiB allocated | 2.45 MiB peak | 830 KiB peak · 0 allocs |
| `top-sellers-10k` | 3.51 MiB peak · 20,071 allocs | 3.37 MiB peak · 28,432 allocs | 7 MiB allocated | 2.99 MiB peak | 977 KiB peak · 0 allocs |

</details>

<!-- bench:end -->

To measure on your own machine, or to compare two commits, see
[bench/README.md](bench/README.md).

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
