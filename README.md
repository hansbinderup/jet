# Jet

**Jet (JSON Expression Transpiler)** is a small, readable logic language that
lives in JSON. You write rules by hand, upload them, and a device evaluates
them directly:

```json
{
  "jet": "0.1",
  "types":   { "Order": { "price": "double", "qty": "int" } },
  "inputs":  { "orders": "list<Order>", "country": "string", "is_member": "bool = false" },
  "steps": {
    "total":       "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship":   "is_member || total >= 500",
    "fee":         "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
}
```

The language is described in [SPEC.md](SPEC.md).

## Try it in the browser

The **Jet sandbox** is a single HTML page with the JavaScript runtime built
in: pick one of the examples, edit the rule or its inputs, and the outputs
update as you type. It needs no server, so you can open the file straight
from disk.

* **From a release:** download
  [`jet-sandbox.html`](https://github.com/hansbinderup/jet/releases/latest/download/jet-sandbox.html)
  and open it in a browser.
* **From this repository:** run `python3 demo/build.py` (or `npm run demo`)
  and open `dist/demo/jet-sandbox.html`.

The examples live in [`demo/examples/`](demo/examples), one JSON file each;
see [demo/README.md](demo/README.md) to add one.

## Using it

Each release ships one self-contained runtime file per language. You don't
need anything else from this repository.

**C++17** (`jet.hpp`, depends only on [nlohmann/json](https://github.com/nlohmann/json)):

```cpp
#include <jet/jet.hpp>

jet::Program rules = jet::Program::parse(rules_text);  // throws jet::Error if the rules are invalid
nlohmann::json out = rules.evaluate(inputs);           // throws jet::RuntimeError
```

**JavaScript** (`jet.js`, no dependencies, ES module):

```js
import { Program } from "./jet.js";

const rules = new Program(rulesJson);   // throws JetError if the rules are invalid
const out = rules.evaluate(inputs);     // throws JetRuntimeError
```

**Your own functions** (regex, lookups, anything) can be registered with a
signature and called from rules like methods:

```cpp
jet::Functions fns;
fns.add("matches", "string, string -> bool", [](const nlohmann::json& args) -> nlohmann::json {
    return std::regex_search(args[0].get<std::string>(), std::regex(args[1].get<std::string>()));
});
auto rules = jet::Program::parse(rules_text, fns);   // rules: "email.matches('^[^@]+@')"
```

Functions can also return untyped data as `json`, which rules can then pick apart, e.g.
`"url.fetch().data.items[0].price.as_double()"`.

```js
const rules = new Program(rulesJson, {
  functions: { matches: { sig: "string, string -> bool", fn: ([s, re]) => new RegExp(re).test(s) } },
});
```

Loading parses and type-checks the rules once, so a bad upload fails right
away with a message such as `steps.total, column 12: unknown name 'qty'`.
After that, `evaluate` can run as often as you like.

## How the runtimes are made

The runtimes are generated. Nobody edits `jet.hpp` or `jet.js` directly.

```
spec/jet.spec.json      every operator and method: token, precedence, type signatures
langs/<lang>/ops.*      one ordinary, tagged function per operator, e.g. `// jet:op add_int`
langs/<lang>/*.in       the rest of that runtime: parser, type checker, evaluator, JSON in/out
generator/              checks every spec entry is implemented in every language, then assembles dist/<lang>/...
conformance/cases/      shared test cases every runtime must pass
```

The generator also precomputes type checking (`generator/resolve.py`), so
the runtimes only look calls up in a table.

* **Adding an operator** means one entry in the spec and one tagged function
  per language.
* **Adding a language** means a new `langs/<lang>/` plus a conformance runner.

[CONTRIBUTING.md](CONTRIBUTING.md) walks through both.

## Development

Requires Python 3.9+ to generate, Node.js 20+ for the JS tests, and CMake plus
a C++17 compiler for the C++ tests.

```sh
python3 generator/generate.py          # writes dist/js/jet.js and dist/cpp/include/jet/jet.hpp
npm run test:js                        # generate + run the conformance suite on jet.js
npm run demo                           # build the sandbox page: dist/demo/jet-sandbox.html
npm run test:cpp                       # generate + build + run the conformance suite on jet.hpp
```

## Status

v0.1 covers values, arithmetic, comparisons, `if`, list iteration (`map`,
`filter`, `all`, `any`, `sum`, `size`), math (`abs`, `min`, `max`, `clamp`,
`floor`, `ceil`, `round`, `pow`, `sqrt`), conversions (`int`, `double`,
`string`), a `json` type for untyped data, and host functions. Methods can be
called either way: `max(a, b)` or `a.max(b)`.
