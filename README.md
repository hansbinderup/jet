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

Loading parses and type-checks the rules once, so a bad upload fails right
away with a message such as `steps.total, column 12: unknown name 'qty'`.
After that, `evaluate` can run as often as you like.

## How the runtimes are made

The runtimes are generated. Nobody edits `jet.hpp` or `jet.js` by hand.

```
spec/jet.spec.json        every operator and method: token, precedence, type signatures
langs/<lang>/pack.json    how <lang> implements each overload, one line each
langs/<lang>/*.in         the core of that runtime: parser loop, type checker, evaluator skeleton
generator/generate.py     combines the spec and a pack into dist/<lang>/...
generator/resolve.py      precomputes overload resolution (type checking) into a lookup table
conformance/cases/        shared test cases every runtime must pass
```

Type checking is mostly done by the generator. It enumerates every
operator and argument shape, applies the promotion rules, and emits a lookup
table such as `binary:+(int,double) -> add_double, double`. A runtime only
builds the key, looks it up and applies one of five small result rules, so
cores contain no type unification.

* **Adding an operator** means one entry in `spec/jet.spec.json` plus one
  line in each `langs/*/pack.json`. The generator refuses to run if a pack is
  missing an implementation.
* **Adding a language** means a new `langs/<lang>/` with a core template and
  a `pack.json`. Then add a conformance runner for it.

## Development

Requires Python 3.9+ to generate, Node.js 20+ for the JS tests, and CMake plus
a C++17 compiler for the C++ tests.

```sh
python3 generator/generate.py          # writes dist/js/jet.js and dist/cpp/include/jet/jet.hpp
npm run test:js                        # generate + run the conformance suite on jet.js
npm run test:cpp                       # generate + build + run the conformance suite on jet.hpp
```

## Status

v0.1 covers the basics: values, arithmetic, comparisons, `if` and list
iteration (`map`, `filter`, `all`, `any`, `sum`, `size`).
