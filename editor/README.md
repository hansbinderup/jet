# Editor support

`completion.js` is code completion for Jet rules that any editor can use. It
has no dependencies and doesn't need a runtime: give it the spec
(`spec/jet.spec.json`) and, optionally, your app's host functions.

```js
import { createCompleter } from "./completion.js";

const completer = createCompleter(spec, { functions: { matches: { sig: "string, string -> bool", doc: "regex match" } } });

// A whole rule file (the JSON text) and a cursor offset into it:
const result = completer.complete(text, offset);
// null, or { from, to, items: [{ label, kind, detail, doc, insert, caret }] }

// One expression on its own, e.g. a form field:
completer.completeExpression("orders.f", 8, { types, inputs, steps, step: "total" });
```

To apply an item, replace `text[from, to)` with `item.insert` and put the
cursor at `from + item.caret` (inside the parentheses for a method that takes
arguments). Items come sorted best first. `kind` is one of `method`,
`function` (a host function, or a method called as `f(x)`), `field`,
`variable` (a lambda parameter), `input`, `step`, `keyword`, `type`, `record`
and `key`. `detail` is the signature with the receiver's types filled in, such
as `filter(fn<Order, bool>) → list<Order>`; `doc` is the spec's description
and first example.

What it completes:

* in a step: inputs, other steps, lambda parameters, keywords and functions;
  after a `.`, the fields of a record and the methods that accept the value
  on the left (it works out types through steps, method chains and lambdas);
* the type of an input or a record field (`list<>`, `int`, record names);
* names in `outputs`, and the top-level keys.

It reads half-typed JSON and expressions and never throws for anything in the
text. When it can't work out a type it offers every method rather than none.

The docs sandbox uses it for the Examples editor and the builder's step fields
(`demo/app/autocomplete.js` is the popup). A VS Code extension or a language
server would map the items onto its own completion items; nothing in this file
depends on a browser. Tests: `node editor/completion.test.mjs` (part of
`npm run test:js`).
