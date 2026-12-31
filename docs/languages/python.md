# Jet for Python

A single module, `jet_lang_runtime`, packaged as
[`jet-lang-runtime`](https://pypi.org/project/jet-lang-runtime/) on PyPI. It has no
dependencies beyond the standard library. Python 3.10+, with type hints.

## Install

```sh
pip install jet-lang-runtime     # pip
uv add jet-lang-runtime          # uv, in a uv project
uv pip install jet-lang-runtime  # uv, in any virtual environment
```

```python
from jet_lang_runtime import Program, JetError, JetRuntimeError
```

Without pip, download
[`jet_lang_runtime.py`](https://github.com/hansbinderup/jet/releases/latest/download/jet_lang_runtime.py)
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

Only loading and evaluating can fail. The other examples on this page leave the
handling out to stay short.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `Program(...)` | The rule is wrong: bad syntax, an unknown name, a type mismatch | Reject the rule, report the message and keep the version you have |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: one is missing, a division by zero, a host function raised | Fail this call only. The program is fine for the next one |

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

In code, match on the error's `code`, not on its message, which can change in any
release. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) has a cache that keeps the old version when a new one
fails to load.

## Validating rules in an editor

`validate` checks a program without raising and returns every problem, so a
rule builder can underline them all at once. It takes the same `functions`
argument as `Program`.

```python
from jet_lang_runtime import validate

problems = validate(rules_json)   # [] when the rules are fine
# [{'code': 'unknown_field', 'message': "Order has no field 'qnty'", 'path': 'steps.total',
#   'line': 1, 'column': 29, 'hint': "did you mean 'qty'?"}]
```

A `JetError` raised by `Program(...)` carries the same fields (`code`,
`path`, `line`, `column`, `hint`) plus `problems`, the full list. [Problem codes](../../SPEC.md#problem-codes)
lists the codes.

## Your own functions

Add them to a `Functions` object and pass it when loading. Each one has a name,
a signature and a function that takes the arguments as a list and returns JSON
of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```python
import re
from jet_lang_runtime import Functions, Program

functions = Functions()   # add raises JetError, see Errors
functions.add("matches", "string, string -> bool", lambda a: re.search(a[1], a[0]) is not None)
functions.add("lookup", "string -> json", lambda a: cache.get(a[0]))

rules = Program(rules_json, functions)
```

| When | What fails | You get |
|---|---|---|
| You register it (`add`) | A name built into Jet, or a signature it can't read | `JetError`, `invalid_function` |
| A rule loads | A call with the wrong argument types | `JetError` |
| A rule runs | The function raised | `JetRuntimeError` |

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

## Compiling rules for micro-jet

`to_bytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a server in Python can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is a module of its own, so an app that only evaluates rules never imports it.

```python
from jet_lang_runtime.bytecode import to_bytecode, Target

# For microjet_load_bytecode on the device
data = to_bytecode(rules_json)

# With host functions, and for a device built with fewer features
small = to_bytecode(rules_json, functions, target=Target.NUMERIC)
```

* **Rule:** pass the JSON text rather than a dict, so the bytecode records its hash.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or your own, such as `Target(strings=False)`.

[Bytecode](bytecode.md) covers the rest: host functions, errors, and loading on the
device.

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

* Inputs with a default (`"bool = false"`) may be left out.
* Strings count Unicode code points.
* An `int` that overflows 64 bits is an error, even though Python's have no limit.
