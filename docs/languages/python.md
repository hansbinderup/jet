# Jet for Python

A single module, `jet_runtime`, with no dependencies beyond the standard
library. Python 3.10+, with type hints.

## Install

```sh
pip install jet-lang-runtime     # pip
uv add jet-lang-runtime          # uv, in a uv project
uv pip install jet-lang-runtime  # uv, in any virtual environment
```

```python
from jet_runtime import Program, JetError, JetRuntimeError
```

Without pip, download
[`jet_runtime.py`](https://github.com/hansbinderup/jet/releases/latest/download/jet_runtime.py)
from the latest release and put it next to your code.

## Load and evaluate

```python
# Load once: parses and type-checks the rules. Accepts a dict or a JSON string.
try:
    rules = Program(rules_json)
except JetError as e:
    return report(f"rule rejected: {e}")

# Evaluate as often as you like.
try:
    out = rules.evaluate({"orders": [], "country": "DK"})   # {'fee': 39, 'total': 0.0}
except JetRuntimeError as e:
    report(f"evaluation failed: {e}")
```

`rules.input_names` and `rules.output_names` list what the program expects
and returns.

## Errors

| Error | When | Example message |
|---|---|---|
| `JetError` | Loading: syntax, unknown name, type mismatch, cycle | `steps.total, column 12: unknown name 'qty'` |
| `JetRuntimeError` | Evaluating: bad input, division by zero, index out of range, a host function raised | `division by zero` |

```python
try:
    Program(uploaded)
except JetError as e:
    reject_upload(str(e))
```

## Validating rules in an editor

`validate` checks a program without raising and returns every problem, so a
rule builder can underline them all at once. It takes the same `functions`
argument as `Program`.

```python
from jet_runtime import validate

problems = validate(rules_json)   # [] when the rules are fine
# [{'code': 'unknown_field', 'message': "Order has no field 'qnty'", 'path': 'steps.total',
#   'line': 1, 'column': 29, 'hint': "did you mean 'qty'?"}]
```

A `JetError` raised by `Program(...)` carries the same fields (`code`,
`path`, `line`, `column`, `hint`) plus `problems`, the full list. The codes
are listed in [SPEC.md](../../SPEC.md#validation).

## Your own functions

Pass `functions` when loading. Each one has a signature and a function that
takes the arguments as a list and returns JSON of the declared result type.
Rules call them like methods (`email.matches('...')`) or like functions
(`matches(email, '...')`).

```python
import re

functions = {
    "matches": {"sig": "string, string -> bool", "fn": lambda a: re.search(a[1], a[0]) is not None},
    "lookup":  {"sig": "string -> json",         "fn": lambda a: cache.get(a[0])},
}

try:
    rules = Program(rules_json, functions=functions)
except JetError as e:
    report(str(e))   # e.g. a call with the wrong argument types
```

A `(sig, fn)` tuple works too. Signatures are checked when the rules load, so
a call with the wrong argument types is rejected before anything runs. A
function can't replace a built-in. An exception raised by a function becomes a
`JetRuntimeError`. Functions are synchronous: fetch remote data before calling
`evaluate` and hand it to the rules as a `json` input.

## Types at the boundary

| Jet | Python in | Python out |
|---|---|---|
| `bool` | `True` / `False` | `bool` |
| `int` | `int` (64-bit), or a whole `float` such as `3.0` | `int` |
| `double` | `int` or `float` | `float` |
| `string` | `str` | `str` |
| `list<T>` | `list` or `tuple` | `list` |
| record | `dict` with the declared fields | `dict` |
| `json` | anything `json.loads` returns, `None` included | as is |

Inputs with a default (`"bool = false"`) may be left out. Strings count Unicode
code points, as in every Jet runtime. Integer overflow beyond 64 bits is an
error, even though Python ints have no limit.

## Building from source

The module is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally:

```sh
npm run test:python   # generate jet_runtime.py and run the conformance suite
```

or, without Node.js:

```sh
python3 generator/generate.py python && python3 conformance/run-py.py
```
