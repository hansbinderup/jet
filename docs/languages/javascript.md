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

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `new Program` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function threw | Fail this call only. The program is fine and can evaluate the next inputs. |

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

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

## Limiting how much a rule may do

A rule that does too much work, such as deeply nested loops over long lists, fails with a
`JetRuntimeError` instead of blocking your app. The limit is 10,000,000, about 1 per round of a loop and per
list item read. Set another when you load the rule:

```js
const rules = new Program(rulesJson, { maxWork: 1_000_000 });
```

[How Jet runs](../guide/how-jet-runs.md#how-much-a-rule-may-do) says what counts and when to change it.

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
const rules = new Program(rulesJson, {
  functions: {
    matches: { sig: "string, string -> bool", fn: ([s, re]) => new RegExp(re).test(s) },
    lookup:  { sig: "string -> json",         fn: ([key]) => cache.get(key) ?? null },
  },
});
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs: that is a load error. A function that
fails during `evaluate` causes a runtime error. [Errors](#errors) covers both. A function can't replace a built-in.
Functions are synchronous: fetch remote data before calling `evaluate` and
hand it to the rules as a `json` input.

## Compiling rules for micro-jet

`toBytecode`, in a module of its own, compiles a program to
[micro-jet](bytecode.md) bytecode, so a server in JavaScript can send
devices rules they load without parsing or type checking (format in
[SPEC.md](../../SPEC.md#10-bytecode-optional)). An app that only evaluates
rules never imports it, so it doesn't carry it.

```js
import { toBytecode, Target } from "@jet-lang/runtime/bytecode";

const bytes = toBytecode(rulesJson); // a Uint8Array: load it on the device with microjet_load_bytecode
```

Pass the JSON text, so the bytecode records its hash. A rule that calls host
functions needs them passed as the devices register them, with the same
signatures: `toBytecode(rulesJson, { functions })` (their `fn` is never
called).

It throws `JetError` like loading for a program with problems, and with the
code `unsupported` for one micro-jet can't run, such as one with a `json`
value. `toBytecode(rulesJson, { target: Target.numeric })` compiles for a
micro-jet built with fewer features (a preset, or an object with `doubles`,
`strings`, `lists`, `dates` and `hostFunctions`), and throws `unsupported`,
naming the feature, for a rule that needs one the device leaves out.
Compile for the micro-jet release your devices run: they refuse bytecode from
another release. The output is the same, byte for byte, as the other runtimes'
`to_bytecode`.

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
