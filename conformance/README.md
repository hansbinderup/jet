# Conformance suite

Every runtime must pass every case in `cases/`. A case file is:

```json
{
  "name": "...",
  "functions": ["matches"],
  "program": { ...Jet program... },
  "cases": [
    { "name": "...", "inputs": { ... }, "outputs": { ... } },
    { "name": "...", "inputs": { ... }, "error": true },
    { "name": "...", "inputs_text": "{\"a\": 1", "error": true }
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
| `limit` | `double, double, double -> double` | `min(max(a0, a1), a2)` |
| `total_qty` | `list<Item> -> int` | sum of `qty` over the items |
| `point` | `int, int -> Point` | returns `{"x": a0, "y": a1}` |
| `bad_result` | `int -> int` | returns the string `"oops"` (must be rejected) |
| `boom` | `int -> int` | throws an error |
| `fetch` | `string -> json` | for `"https://api.example/items"` returns `{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}`, otherwise `{"error": "not found"}` |
| `count_keys` | `json -> int` | number of members (object) or elements (array) |

`fixed_functions` (optional) registers more host functions, which always return the
same value, whatever it is: `{"no_bool": {"sig": "int -> bool", "returns": 1}}`.

`bad_functions` (optional) lists registrations that must fail:
`{"name": "size", "sig": "int -> int", "error": "..."}`. Loading the program with only
that function is a load error with the code `invalid_function` and a message that
contains `function 'size': ` followed by `error`.

## What a runner checks

A runner also checks that the runtime has the whole API in
[SPEC.md](../SPEC.md#11-runtime-api). For every case file, not only the ones
named `api-*`:

1. `validate` gives the problems the file expects, or none, for the program's text
   and for parsed JSON.
2. Loading fails exactly when `validate` gave problems. The error is the first of
   them (`code`, `path`, `line`, `column`, `hint` and the message) and carries
   all of them in the same order.
3. The program loads from its text and from parsed JSON. When the file has
   `source` instead of `program`, there is only text.
4. The input names are the keys of `inputs` and the output names are `outputs`,
   both in the order they are written, and the runtime's language version is the
   program's `jet`.
5. Every case gives the same result with its inputs as values and as JSON text.
   A case with `inputs_text` instead of `inputs` has only the text, which need
   not be valid JSON.
   A case with `work` also runs with that as its limit, where it must pass, and with one less, where it must
   fail with the error for too much [work](../SPEC.md#work).

micro-jet has a C API of its own, so its runner only runs the programs and cases. It
reports one problem per load, so a file with several problems in `steps` also loads
once per problem, without the other bad steps.

## Threads

`--threads N [--seconds S]` runs the cases from N threads at once instead, in every
runtime whose threads can share a program (all but JavaScript and Dart). `scripts/test-threads.sh` builds
and runs them, under ThreadSanitizer where the language has it (C++, micro-jet, Rust and Swift), and CI
does that for every pull request.

1. All threads start together, and each validates, loads, compiles to bytecode and evaluates every
   file in the same order. So whatever a runtime sets up on first use, it sets up on many threads at once.
2. For S seconds after that, each thread goes around the files from a place of its own and runs
   their cases. All threads evaluate the same loaded programs. Now and then a thread loads one again and
   swaps it in, while others may be evaluating the old one.

`work-limit-*.json` are left out: each does as much work as the default limit allows, which takes too much
memory when many threads do it at once.

Every result must be what the case says, as in a normal run. C#, Kotlin and Python have no race detector,
so there a race is only found when it gives a wrong result or an error.

Runners: `run-js.mjs` (JavaScript), `cpp/` (C++), `run-py.py` (Python), `csharp/` (C#), `rust/` (Rust), `kotlin/` (Kotlin), `swift/` (Swift), `dart/` (Dart: `run.dart`
natively, and `run-web.mjs` compiled to JavaScript and to WebAssembly).
