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
rules = Program(rules_json)   # raises JetError

# Evaluate as often as you like. Raises JetRuntimeError on bad inputs.
out = rules.evaluate({"orders": [], "country": "DK"})   # {'fee': 39, 'total': 0.0}
```

> [!WARNING]
> `Program(...)` raises `JetError` if the rule is broken, and `evaluate` raises
> `JetRuntimeError` if the inputs are bad. [Errors](#errors) shows how to catch both.

`evaluate` also takes the inputs as a JSON string. `rules.input_names` and
`rules.output_names` list what the program expects and returns.

A loaded `Program` never changes, so one instance can evaluate on many threads
at once. Threads only make evaluation faster on a free-threaded Python (such as
3.14t). With the GIL they take turns, so use processes for that, and load the
rule once in each.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `Program(...)` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function raised | Fail this call only. The program is fine and can evaluate the next inputs. |

```python
# Loading: the rule is wrong. Reject it and keep the version you have.
try:
    rules = Program(text)
except JetError as e:
    report(str(e))   # steps.total, column 12: unknown name 'qty'

# Evaluating: these inputs are wrong. Fail this call; the program still works.
try:
    return rules.evaluate(inputs)
except JetRuntimeError as e:
    report(str(e))   # division by zero
```

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

## Limiting how much a rule may do

A rule that does too much work, such as deeply nested loops over long lists, fails with a
`JetRuntimeError` instead of blocking your app. The limit is 10,000,000, about 1 per round of a loop and per
list item read. Set another when you load the rule:

```python
rules = Program(rules_json, max_work=1_000_000)
```

[How Jet runs](../guide/how-jet-runs.md#how-much-a-rule-may-do) says what counts and when to change it.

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

rules = Program(rules_json, functions={
    "matches": {"sig": "string, string -> bool", "fn": lambda a: re.search(a[1], a[0]) is not None},
    "lookup":  {"sig": "string -> json",         "fn": lambda a: cache.get(a[0])},
})
```

A `(sig, fn)` tuple works too. Signatures are checked when the rules load, so
a call with the wrong argument types is rejected before anything runs. A
function can't replace a built-in. An exception raised by a function becomes a
`JetRuntimeError` (see [Errors](#errors)). Functions are synchronous: fetch remote data before calling
`evaluate` and hand it to the rules as a `json` input.

## Compiling rules for micro-jet

`to_bytecode`, in a module of its own, compiles a program to
[micro-jet](bytecode.md) bytecode, so a server in Python can send devices
rules they load without parsing or type checking (format in
[SPEC.md](../../SPEC.md#10-bytecode-optional)). An app that only evaluates
rules never imports it.

```python
from jet_runtime.bytecode import to_bytecode, Target

data = to_bytecode(rules_json)  # bytes: load them on the device with microjet_load_bytecode
```

Pass the JSON text, so the bytecode records its hash. A rule that calls host
functions needs them passed as the devices register them, with the same
signatures: `to_bytecode(rules_json, functions)` (their functions are never
called).

It raises `JetError` like loading for a program with problems, and with the
code `unsupported` for one micro-jet can't run, such as one with a `json`
value. `to_bytecode(rules_json, target=Target.NUMERIC)` compiles for a
micro-jet built with fewer features (a preset, or a `Target` such as
`Target(strings=False)`), and raises `unsupported`,
naming the feature, for a rule that needs one the device leaves out. Compile
for the micro-jet release your devices run: they refuse bytecode from another
release. The output is the same, byte for byte, as the other runtimes'.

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
