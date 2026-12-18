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
const rules = new Program(rulesJson);

// Evaluate as often as you like.
const out = rules.evaluate({ orders: [], country: "DK" });   // { fee: 39, total: 0 }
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
const rules = new Program(rulesJson, {
  functions: {
    matches: { sig: "string, string -> bool", fn: ([s, re]) => new RegExp(re).test(s) },
    lookup:  { sig: "string -> json",         fn: ([key]) => cache.get(key) ?? null },
  },
});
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

## Signed rules (experimental)

If rules reach devices through something you don't fully trust (a CDN, a message
broker, a file on an SD card, a cache on the device), you can sign them. Jet does no
crypto itself and has no dependencies: you pass in `sign` and `verify` built on the
crypto you already use. Over plain HTTPS from your own server you likely don't need this.

On the server, `createEnvelope` checks the rules and signs them:

```js
import { createEnvelope } from "@jet-lang/runtime";
import { createPrivateKey, sign } from "node:crypto";

const key = createPrivateKey(process.env.JET_SIGNING_KEY);   // Ed25519, PEM
const envelope = await createEnvelope(
  rules,
  { alg: "ed25519", kid: "prod-2026", program: "shipping", version: 7 },
  (bytes) => new Uint8Array(sign(null, bytes, key)),
);
// { "jet_envelope": 1, "protected": "eyJhbGci...", "payload": "eyJqZXQi...", "sig": "q3Vm..." }
```

On the device, `loadEnvelope` refuses to load anything until `verify` returns `true`.
In a browser (or Node) with WebCrypto:

```js
import { loadEnvelope } from "@jet-lang/runtime";

const keys = {
  "prod-2026": await crypto.subtle.importKey("raw", PROD_2026_PUBLIC_KEY, "Ed25519", false, ["verify"]),
};

const { program, header } = await loadEnvelope(await response.text(), {
  verify: (bytes, sig, h) =>
    h.alg === "ed25519" && Object.hasOwn(keys, h.kid) && crypto.subtle.verify("Ed25519", keys[h.kid], sig, bytes),
  program: "shipping",          // refuse other rule sets
  minVersion: lastVersion,      // refuse older rules (rollback)
});
lastVersion = header.version;
program.evaluate({ total: 120 });
```

- `verify` is required, gets the exact signed bytes, and must return exactly `true`
  (or a Promise of it). A throw or any other value rejects the envelope.
- The signature covers the header too, so `kid`, `program` and `version` can't be
  changed without breaking it.
- Errors are `JetError`s with code `invalid_envelope`, `bad_signature`,
  `wrong_program`, `old_version`, or the usual load error for bad rules.
- Keep the public keys in the app, not next to the rules. Use `kid` to rotate them.

The envelope is plain JSON:
`{"jet_envelope": 1, "protected": b64url(header), "payload": b64url(rules), "sig": b64url(signature)}`,
where the signature is over the ASCII bytes of `protected + "." + payload` (the JWS
layout). Test vectors are in
[conformance/envelope/vectors.json](../../conformance/envelope/vectors.json).

## Building from source

The module is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally:

```sh
npm run test:js      # generate jet.js and run the conformance suite
```
