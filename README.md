<div align="center">

<img src="docs/assets/banner.svg" alt="Jet: readable logic in JSON. Write it by hand, evaluate it anywhere." width="100%">

[![CI](https://github.com/hansbinderup/jet/actions/workflows/ci.yml/badge.svg)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver&color=22c55e)](https://github.com/hansbinderup/jet/releases)
[![Sandbox](https://img.shields.io/badge/sandbox-live-22c55e)](https://hansbinderup.github.io/jet/)

<a href="https://hansbinderup.github.io/jet/"><img src="https://img.shields.io/badge/Try%20Jet%20in%20your%20browser-%E2%86%92-22c55e?style=for-the-badge&labelColor=0b1120" alt="Try Jet in your browser" height="36"></a>

[Language reference](SPEC.md) ·
[Languages](#languages) ·
[Documentation](#documentation) ·
[Contributing](CONTRIBUTING.md)

</div>

---

Jet (JSON Expression Transpiler) is a small, typed expression language that
lives inside JSON. Rules stay readable for the people who write them, and
every runtime loads the JSON directly: no compile step, no build server.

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
- **One file per language.** Drop in a single header or module. No other dependencies, apart from nlohmann/json for C++.
- **Editor friendly.** `validate()` returns every problem at once, with line, column and a "did you mean" hint.
- **Extensible.** Register your own functions (regex, lookups, HTTP data) with a typed signature.

## Languages

| Language | Runtime | Needs | Status | Docs |
|---|---|---|---|---|
| **C++17** | [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp) | [nlohmann/json](https://github.com/nlohmann/json) | ![Available](https://img.shields.io/badge/available-22c55e) | [Guide](docs/languages/cpp.md) |
| **JavaScript** | [`jet.js`](https://github.com/hansbinderup/jet/releases/latest/download/jet.js) | nothing | ![Available](https://img.shields.io/badge/available-22c55e) | [Guide](docs/languages/javascript.md) |
| **Python** | [`jet_runtime.py`](https://github.com/hansbinderup/jet/releases/latest/download/jet_runtime.py) | nothing (3.10+) | ![Available](https://img.shields.io/badge/available-22c55e) | [Guide](docs/languages/python.md) |
| **.NET** | [`Jet.cs`](https://github.com/hansbinderup/jet/releases/latest/download/Jet.cs) | nothing (.NET 8+) | ![Available](https://img.shields.io/badge/available-22c55e) | [Guide](docs/languages/csharp.md) |
| **Rust** | | | ![Planned](https://img.shields.io/badge/planned-475569) | |

Every runtime is a single file attached to each
[release](https://github.com/hansbinderup/jet/releases), and is also
packaged: `npm install @jet-lang/runtime` for JavaScript, `pip install jet-lang-runtime`
(or `uv add jet-lang-runtime`) for Python, `dotnet add package JetLang.Runtime`
for .NET, and a CMake package (`jet::jet`, works with FetchContent) for C++. Want another
language? See [adding a language](CONTRIBUTING.md).

## Quick start

<table>
<tr><th>C++</th><th>JavaScript</th><th>Python</th><th>C#</th></tr>
<tr>
<td>

```cpp
#include <jet/jet.hpp>

auto rules = jet::Program::parse(text);
nlohmann::json out = rules.evaluate(inputs);
```

</td>
<td>

```js
import { Program } from "@jet-lang/runtime";

const rules = new Program(json);
const out = rules.evaluate(inputs);
```

</td>
<td>

```python
from jet_runtime import Program

rules = Program(text)
out = rules.evaluate(inputs)
```

</td>
<td>

```csharp
using Jet;

var rules = new JetProgram(text);
var output = rules.Evaluate(inputs);
```

</td>
</tr>
</table>

Load once, then evaluate as often as you like. Each guide covers errors,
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

## Try it

The **[Jet sandbox](https://hansbinderup.github.io/jet/)** runs the JavaScript
runtime in your browser. Pick an example, edit the rule or its inputs, and the
outputs update as you type. The examples live in
[`demo/examples/`](demo/examples); [demo/README.md](demo/README.md) shows how
to add one.

## Writing rules with AI

The repository ships a [Claude Code](https://claude.com/claude-code) skill,
[`.claude/skills/jet-rules`](.claude/skills/jet-rules/SKILL.md), that teaches
an AI assistant to turn a description in words into a Jet rule. It covers the
program shape, the functions, the usual mistakes, and a check script that
validates the rule, evaluates sample inputs and prints a sandbox link to try
the result. Open the repository in Claude Code and ask, e.g. "write a Jet rule
that gives free shipping to members or orders over 500". Other assistants can
read the same `SKILL.md` as instructions.

## Documentation

| Guide | What's in it |
|---|---|
| [Language reference](SPEC.md) | Program format, types, every operator and method, errors |
| [C++ guide](docs/languages/cpp.md) | Install, load and evaluate, errors, your own functions |
| [JavaScript guide](docs/languages/javascript.md) | Install, load and evaluate, errors, your own functions |
| [Python guide](docs/languages/python.md) | Install, load and evaluate, errors, your own functions |
| [.NET guide](docs/languages/csharp.md) | Install, load and evaluate, errors, your own functions |
| [Sandbox examples](demo/README.md) | How the sandbox works and how to add an example |
| [Contributing](CONTRIBUTING.md) | Adding an operator, adding a language, releasing |

## How it works

The runtimes are generated, so adding a language or an operator stays small.

```mermaid
flowchart LR
  spec["spec/jet.spec.json<br/>every operator and its types"] --> gen
  packs["langs/&lt;lang&gt;/<br/>tagged functions + core"] --> gen
  gen["generator/"] --> hpp["jet.hpp"]
  gen --> js["jet.js"]
  gen --> py["jet_runtime.py"]
  gen --> cs["Jet.cs"]
  gen --> more["…"]
  cases["conformance/cases"] -. tests .-> hpp & js & py & cs
```

- **Adding an operator** means one spec entry and one tagged function per language.
- **Adding a language** means a new `langs/<lang>/` and a conformance runner.

[CONTRIBUTING.md](CONTRIBUTING.md) walks through both.

## Development

You need Python 3.9+, Node.js 20+, CMake with a C++17 compiler, and the .NET 8 SDK or newer.

```sh
npm run test:js     # generate jet.js and run the conformance suite
npm run test:cpp    # generate jet.hpp, build and run the conformance suite
npm run test:python # generate jet_runtime.py and run the conformance suite
npm run test:csharp # generate Jet.cs and run the conformance suite
npm run demo        # build the sandbox: dist/demo/jet-sandbox.html
```

## License

[MIT](LICENSE)
