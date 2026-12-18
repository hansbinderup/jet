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

The package includes TypeScript types. Without npm, download
[`jet.js`](https://github.com/hansbinderup/jet/releases/latest/download/jet.js)
from the latest release and import it directly (`from "./jet.js"`).

## Load and evaluate

```js
// Load once: parses and type-checks the rules. Accepts an object or a JSON string.
let rules;
try {
  rules = new Program(rulesJson);
} catch (e) {
  if (!(e instanceof JetError)) throw e;
  return report(`rule rejected: ${e.message}`);
}

// Evaluate as often as you like.
try {
  const out = rules.evaluate({ orders: [], country: "DK" });   // { fee: 39, total: 0 }
} catch (e) {
  if (!(e instanceof JetRuntimeError)) throw e;
  report(`evaluation failed: ${e.message}`);
}
```

## Errors

| Error | When | Example message |
|---|---|---|
| `JetError` | Loading: syntax, unknown name, type mismatch, cycle | `steps.total, column 12: unknown name 'qty'` |
| `JetRuntimeError` | Evaluating: bad input, division by zero, index out of range, a host function threw | `division by zero` |

```js
try {
  new Program(uploaded);
} catch (e) {
  if (e instanceof JetError) rejectUpload(e.message);
  else throw e;
}
```

## Validating rules in an editor

`validate` checks a program without throwing and returns every problem, so a
rule builder can underline them all at once. It takes the same `functions`
option as `Program`.

```js
import { validate } from "./jet.js";

const problems = validate(rulesJson);   // [] when the rules are fine
// [{ code: "unknown_field", message: "Order has no field 'qnty'", path: "steps.total",
//    line: 1, column: 29, hint: "did you mean 'qty'?" }]
```

A `JetError` thrown by `new Program(...)` carries the same fields (`code`,
`path`, `line`, `column`, `hint`) plus `problems`, the full list. The codes
are listed in [SPEC.md](../../SPEC.md#validation).

## Your own functions

Pass `functions` when loading. Each one has a signature and a function that
takes the arguments as an array and returns JSON of the declared result type.
Rules call them like methods (`email.matches('...')`) or like functions
(`matches(email, '...')`).

```js
const functions = {
  matches: { sig: "string, string -> bool", fn: ([s, re]) => new RegExp(re).test(s) },
  lookup:  { sig: "string -> json",         fn: ([key]) => cache.get(key) ?? null },
};

try {
  const rules = new Program(rulesJson, { functions });
} catch (e) {
  if (!(e instanceof JetError)) throw e;
  report(e.message);   // e.g. a call with the wrong argument types
}
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs. A function can't replace a built-in.
Functions are synchronous: fetch remote data before calling `evaluate` and
hand it to the rules as a `json` input.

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

## Building from source

The module is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally:

```sh
npm run test:js      # generate jet.js and run the conformance suite
```
