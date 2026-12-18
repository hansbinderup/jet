<div align="center">

# Jet

**Readable logic in JSON. Write rules by hand, ship them to any device, evaluate them anywhere.**

[![CI](https://github.com/hansbinderup/jet/actions/workflows/ci.yml/badge.svg)](https://github.com/hansbinderup/jet/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hansbinderup/jet?include_prereleases&sort=semver)](https://github.com/hansbinderup/jet/releases)

[**Try it in the browser**](https://hansbinderup.github.io/jet/) ·
[Language reference](SPEC.md) ·
[Languages](#languages) ·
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
- **Extensible.** Register your own functions (regex, lookups, HTTP data) with a typed signature.

## Languages

| Language | Runtime | Needs | Status | Docs |
|---|---|---|---|---|
| **C++17** | [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp) | [nlohmann/json](https://github.com/nlohmann/json) | ✅ Available | [Guide](docs/languages/cpp.md) |
| **JavaScript** | [`jet.js`](https://github.com/hansbinderup/jet/releases/latest/download/jet.js) | nothing | ✅ Available | [Guide](docs/languages/javascript.md) |
| **.NET** | | | 🗓️ Planned | |
| **Rust** | | | 🗓️ Planned | |
| **Python** | | | 🗓️ Planned | |

Every runtime is a single file attached to each
[release](https://github.com/hansbinderup/jet/releases). Want another
language? See [adding a language](CONTRIBUTING.md).

## Quick start

<table>
<tr><th>C++</th><th>JavaScript</th></tr>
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
import { Program } from "./jet.js";

const rules = new Program(json);
const out = rules.evaluate(inputs);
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
| **Logic** | `if … then … else`, `c ? a : b`, `&&`, `\|\|`, `!`, `in` |
| **Arithmetic** | `+ - * / %`, comparisons, string and list `+` |
| **Lists** | `map`, `filter`, `all`, `any`, `sum`, `size`, indexing, lambdas `x => …` |
| **Math** | `abs`, `min`, `max`, `clamp`, `floor`, `ceil`, `round`, `round(x, n)`, `pow`, `sqrt` |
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

## How it works

The runtimes are generated, so adding a language or an operator stays small.

```mermaid
flowchart LR
  spec["spec/jet.spec.json<br/>every operator and its types"] --> gen
  packs["langs/&lt;lang&gt;/<br/>tagged functions + core"] --> gen
  gen["generator/"] --> hpp["jet.hpp"]
  gen --> js["jet.js"]
  gen --> more["…"]
  cases["conformance/cases"] -. tests .-> hpp & js
```

- **Adding an operator** means one spec entry and one tagged function per language.
- **Adding a language** means a new `langs/<lang>/` and a conformance runner.

[CONTRIBUTING.md](CONTRIBUTING.md) walks through both.

## Development

You need Python 3.9+, Node.js 20+, and CMake with a C++17 compiler.

```sh
npm run test:js     # generate jet.js and run the conformance suite
npm run test:cpp    # generate jet.hpp, build and run the conformance suite
npm run demo        # build the sandbox: dist/demo/jet-sandbox.html
```
