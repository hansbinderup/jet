# Conformance suite

Every runtime must pass every case in `cases/`. A case file is:

```json
{
  "name": "...",
  "functions": ["matches"],
  "program": { ...Jet program... },
  "cases": [
    { "name": "...", "inputs": { ... }, "outputs": { ... } },
    { "name": "...", "inputs": { ... }, "error": true }
  ]
}
```

or, for programs that must fail to load, `"compile_error": "<substring of the message>"`
instead of `cases`. Numbers compare by value (`3` equals `3.0`).

`functions` (optional) lists host functions the runner must register before
loading the program. Every runner implements these test functions:

| Name | Signature | Behaviour |
|------|-----------|-----------|
| `matches` | `string, string -> bool` | regex search (ECMAScript syntax) of argument 1 in argument 0 |
| `clamp` | `double, double, double -> double` | `min(max(a0, a1), a2)` |
| `total_qty` | `list<Item> -> int` | sum of `qty` over the items |
| `point` | `int, int -> Point` | returns `{"x": a0, "y": a1}` |
| `bad_result` | `int -> int` | returns the string `"oops"` (must be rejected) |
| `boom` | `int -> int` | throws an error |

Runners: `run-js.mjs` (JavaScript), `cpp/` (C++).
