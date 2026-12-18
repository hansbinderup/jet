<div align="center">

<img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%">

[![CI](https://github.com/hansbinderup/jet/actions/workflows/ci.yml/badge.svg)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver&color=22c55e)](https://github.com/hansbinderup/jet/releases)
[![Sandbox](https://img.shields.io/badge/sandbox-live-22c55e)](https://hansbinderup.github.io/jet/)

<a href="https://hansbinderup.github.io/jet/"><img src="https://img.shields.io/badge/Try%20Jet%20in%20your%20browser-%E2%86%92-22c55e?style=for-the-badge&labelColor=0b1120" alt="Try Jet in your browser" height="36"></a>

[Install](#install) ·
[Quick start](#quick-start) ·
[Performance](#performance) ·
[Language reference](SPEC.md) ·
[Contributing](CONTRIBUTING.md)

</div>

---

Jet (JSON Expression Transpiler) is a small, typed expression language that
lives inside JSON. Rules stay readable for the people who write them, and
every runtime loads the JSON directly: no compile step, no build server.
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
- **The same answer everywhere.** Every runtime passes one shared conformance suite.
- **One file per language.** No dependencies, apart from nlohmann/json for C++ and serde_json for Rust.
- **Editor friendly.** `validate()` returns every problem at once, with line, column and a "did you mean" hint.
- **Extensible.** Register your own functions (regex, lookups, HTTP data) with a typed signature.
- **Load once, evaluate many.** Load a rule when it arrives and evaluate it in microseconds on every call. See [how Jet runs](docs/guide/how-jet-runs.md) and the [use cases](docs/guide/use-cases.md).

## Install

| Language | Install | Or drop in one file | Guide |
|---|---|---|---|
| ![C++](https://img.shields.io/badge/C%2B%2B17-00599C?logo=cplusplus&logoColor=white) | CMake package `jet::jet` (FetchContent, `find_package`, vcpkg) | [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp) + [nlohmann/json](https://github.com/nlohmann/json) | [C++ guide](docs/languages/cpp.md) |
| ![JavaScript](https://img.shields.io/badge/JavaScript-F7DF1E?logo=javascript&logoColor=black) | `npm install @jet-lang/runtime` | [`jet.js`](https://github.com/hansbinderup/jet/releases/latest/download/jet.js) | [JavaScript guide](docs/languages/javascript.md) |
| ![Python](https://img.shields.io/badge/Python%203.10%2B-3776AB?logo=python&logoColor=white) | `pip install jet-lang-runtime` | [`jet_runtime.py`](https://github.com/hansbinderup/jet/releases/latest/download/jet_runtime.py) | [Python guide](docs/languages/python.md) |
| ![.NET](https://img.shields.io/badge/.NET%208%2B-512BD4?logo=dotnet&logoColor=white) | `dotnet add package JetLang.Runtime` | [`Jet.cs`](https://github.com/hansbinderup/jet/releases/latest/download/Jet.cs) | [.NET guide](docs/languages/csharp.md) |
| ![Rust](https://img.shields.io/badge/Rust%201.70%2B-000000?logo=rust&logoColor=white) | `cargo add jet-lang-runtime` | [`jet.rs`](https://github.com/hansbinderup/jet/releases/latest/download/jet.rs) + [serde_json](https://crates.io/crates/serde_json) | [Rust guide](docs/languages/rust.md) |

The single files are attached to every
[release](https://github.com/hansbinderup/jet/releases).

## Quick start

Load a rule once, then evaluate it as often as you like.

<details open>
<summary><b>JavaScript</b></summary>

```js
import { Program } from "@jet-lang/runtime";

const rules = new Program(json);
const out = rules.evaluate(inputs);
```

</details>

<details>
<summary><b>C++</b></summary>

```cpp
#include <jet/jet.hpp>

auto rules = jet::Program::parse(text);
nlohmann::json out = rules.evaluate(inputs);
```

</details>

<details>
<summary><b>Python</b></summary>

```python
from jet_runtime import Program

rules = Program(text)
out = rules.evaluate(inputs)
```

</details>

<details>
<summary><b>C#</b></summary>

```csharp
using Jet;

var rules = new JetProgram(text);
var output = rules.Evaluate(inputs);
```

</details>

<details>
<summary><b>Rust</b></summary>

```rust
use jet_lang_runtime::Program;

let rules = Program::new(&text)?;
let out = rules.evaluate(&inputs)?;
```

</details>

Each guide covers errors, validation, your own functions and how types map
to JSON.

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

Median time per run on a 4-core cloud container, 2026-12-18. Fastest in **bold**.

**Evaluate**: run a loaded rule on parsed inputs (the hot path).

| Case | C++ | Rust | C# | JavaScript | Python |
|---|---:|---:|---:|---:|---:|
| `shipping` | **836 ns** | 1.24 µs | 2.14 µs | 1.41 µs | 4.76 µs |
| `checkout` | **4.07 µs** | 7.06 µs | 11.5 µs | 4.39 µs | 19.2 µs |
| `orders-10k` | **4.86 ms** | 8.44 ms | 12.5 ms | 6.57 ms | 20.9 ms |
| `top-sellers-10k` | **3.66 ms** | 6.21 ms | 9.43 ms | 5.78 ms | 13.9 ms |

**Load**: parse the rule's JSON text and type check it.

| Case | C++ | Rust | C# | JavaScript | Python |
|---|---:|---:|---:|---:|---:|
| `shipping` | 23.9 µs | **22.8 µs** | 24.1 µs | 254 µs | 239 µs |
| `checkout` | 85.8 µs | **84.0 µs** | 207 µs | 354 µs | 716 µs |
| `orders-10k` | 47.0 µs | 48.4 µs | **43.1 µs** | 221 µs | 409 µs |
| `top-sellers-10k` | **34.1 µs** | 43.2 µs | 35.8 µs | 309 µs | 375 µs |

**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc).

| Case | C++ | Rust | C# | Python |
|---|---:|---:|---:|---:|
| `shipping` | 1016 B peak · 18 allocs | 1.04 KiB peak · 19 allocs | 3.77 KiB allocated | 1.86 KiB peak |
| `checkout` | 4.06 KiB peak · 42 allocs | 4.63 KiB peak · 75 allocs | 16.1 KiB allocated | 4.06 KiB peak |
| `orders-10k` | 3.6 MiB peak · 20,045 allocs | 3.5 MiB peak · 30,066 allocs | 11.7 MiB allocated | 2.45 MiB peak |
| `top-sellers-10k` | 3.51 MiB peak · 20,071 allocs | 3.6 MiB peak · 38,433 allocs | 7 MiB allocated | 2.89 MiB peak |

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
