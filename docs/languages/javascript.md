# Jet for JavaScript

A single ES module, `jet.js`, with no dependencies. It runs in modern browsers
and Node.js 20+.

## Install

```sh
npm install @jet-lang/runtime
```

```js
import { Program, JetError, JetRuntimeError } from "@jet-lang/runtime";
```

The [npm package](https://www.npmjs.com/package/@jet-lang/runtime)
includes TypeScript types. Without npm, download
[`jet.js`](https://github.com/hansbinderup/jet/releases/latest/download/jet.js)
from the latest release and import it directly (`from "./jet.js"`).

## Load and evaluate

```js
// Load once: parses and type-checks the rules. Accepts an object or a JSON string.
const rules = new Program(rulesJson);   // throws JetError

// Evaluate as often as you like. Throws JetRuntimeError on bad inputs.
const out = rules.evaluate({ orders: [], country: "DK" });   // { fee: 39, total: 0 }
```

> [!WARNING]
> `new Program` throws `JetError` if the rule is broken, and `evaluate` throws
> `JetRuntimeError` if the inputs are bad. [Errors](#errors) shows how to catch both.

`evaluate` also takes the inputs as a JSON string. `rules.inputNames` and
`rules.outputNames` list what the program expects and returns.

## Errors

Only loading and evaluating can fail. The other examples on this page leave the
handling out to stay short.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `new Program` | The rule is wrong: bad syntax, an unknown name, a type mismatch | Reject the rule, report the message and keep the version you have |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: one is missing, a division by zero, a host function threw | Fail this call only. The program is fine for the next one |

```js
// Loading: the rule is wrong. Reject it and keep the version you have.
try {
  rules = new Program(text);
} catch (e) {
  if (!(e instanceof JetError)) throw e;
  report(e.message);   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
try {
  return rules.evaluate(inputs);
} catch (e) {
  if (!(e instanceof JetRuntimeError)) throw e;
  report(e.message);   // division by zero
}
```

In code, match on the error's `code`, not on its message, which can change in any
release. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) has a cache that keeps the old version when a new one
fails to load.

## Validating rules in an editor

`validate` checks a program without throwing and returns every problem, so a
rule builder can underline them all at once. It takes the same `functions`
option as `Program`.

```js
import { validate } from "@jet-lang/runtime";

const problems = validate(rulesJson);   // [] when the rules are fine
// [{ code: "unknown_field", message: "Order has no field 'qnty'", path: "steps.total",
//    line: 1, column: 29, hint: "did you mean 'qty'?" }]
```

A `JetError` thrown by `new Program(...)` carries the same fields (`code`,
`path`, `line`, `column`, `hint`) plus `problems`, the full list. [Problem codes](../../SPEC.md#problem-codes)
lists the codes.

## Your own functions

Add them to a `Functions` object and pass it when loading. Each one has a name,
a signature and a function that takes the arguments as an array and returns
JSON of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```js
import { Functions, Program } from "@jet-lang/runtime";

const functions = new Functions()   // add throws JetError, see Errors
  .add("matches", "string, string -> bool", ([s, re]) => new RegExp(re).test(s))
  .add("lookup", "string -> json", ([key]) => cache.get(key) ?? null);

const rules = new Program(rulesJson, { functions });
```

| When | What fails | You get |
|---|---|---|
| You register it (`add`) | A name built into Jet, or a signature it can't read | `JetError`, `invalid_function` |
| A rule loads | A call with the wrong argument types | `JetError` |
| A rule runs | The function threw | `JetRuntimeError` |

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

## Compiling rules for micro-jet

`toBytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a server in JavaScript can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is a module of its own, so an app that only evaluates rules never imports it.

```js
import { toBytecode, Target } from "@jet-lang/runtime/bytecode";

// For microjet_load_bytecode on the device
const bytes = toBytecode(rulesJson);

// With host functions, and for a device built with fewer features
const small = toBytecode(rulesJson, { functions, target: Target.numeric });
```

* **Rule:** pass the JSON text rather than an object, so the bytecode records its hash.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or an object with `doubles`, `strings`, `lists`, `dates` and `hostFunctions`.

[Bytecode](bytecode.md) covers the rest: host functions, errors, and loading on the
device.

## Types at the boundary

| Jet | JS in | JS out |
|---|---|---|
| `bool` | `true` / `false` | same |
| `int` | integer number (up to 2^53) | number |
| `double` | number | number |
| `string` | string | string |
| `list<T>` | array | array |
| record | object with the declared fields | object |
| `json` | anything JSON, `null` included | as is |

Inputs with a default (`"bool = false"`) may be left out.
