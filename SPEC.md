# Jet language specification (v0.1, draft)

Jet (JSON Expression Transpiler) describes runtime logic as JSON. A program
declares typed **inputs**, a list of named **steps** (each a small expression
that reads like code), and the **outputs** to return.

v0.1 deliberately covers only the basics: values, arithmetic, comparisons,
conditionals (`if`) and iteration over lists (`for`). Everything else waits
until these are solid on every target.

Try everything here in the **[Jet sandbox](https://hansbinderup.github.io/jet/)**,
which runs the JavaScript runtime in the browser:

* [Reference](https://hansbinderup.github.io/jet/#reference) lists every
  operator and function with its signatures, generated from
  [`spec/jet.spec.json`](spec/jet.spec.json), so it always matches the
  runtimes. Link one entry with `#reference/<name>`, e.g.
  [`#reference/sort_by`](https://hansbinderup.github.io/jet/#reference/sort_by).
* [Examples](https://hansbinderup.github.io/jet/#examples) runs worked rules that you
  can edit and share; their sources are in [`demo/examples/`](demo/examples).
* [Build your own](https://hansbinderup.github.io/jet/#build) writes a program
  from a form and shows each step's value or error as you type.

## 1. Program format

A program is a JSON object, conventionally stored as `*.jet.json`:

```json
{
  "jet": "0.1",
  "types": {
    "Order": { "price": "double", "qty": "int" }
  },
  "inputs": {
    "orders":    "list<Order>",
    "country":   "string",
    "is_member": "bool = false"
  },
  "steps": {
    "total":       "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship":   "is_member || total >= 500.0",
    "fee":         "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
}
```

| Key       | Required | Meaning |
|-----------|----------|---------|
| `jet`     | yes      | Language version. Must be `"0.1"`. |
| `types`   | no       | Named record types: name to `{ field: type }`. |
| `inputs`  | no       | Input name to type string, optionally `type = default`. |
| `steps`   | yes      | Step name to expression string. |
| `outputs` | yes      | Names of inputs or steps to return. |

Rules:

* Names match `[A-Za-z_][A-Za-z0-9_]*` and must not be a keyword.
* Input, step and type names share one namespace with no duplicates.
* A step may refer to any input and any other step, in any order. JSON
  objects are unordered, so runtimes evaluate steps in dependency order. A
  circular reference (including a step referring to itself) is a load error,
  so every program terminates.
* A default value is a literal expression (`false`, `0`, `'DK'`, `[]`, ...) of
  the input's type. An input without a default is required.

## 2. Types

| Type        | Values | Notes |
|-------------|--------|-------|
| `bool`      | `true`, `false` | |
| `int`       | 64-bit signed integer | JS target: exact up to 2^53. |
| `double`    | IEEE-754 binary64 | |
| `string`    | UTF-8 text | |
| `json`      | any JSON value, including `null` | untyped data; see 5b |
| `list<T>`   | ordered list of `T` | |
| `Name`      | record declared in `types` | fields are read-only |

There is no null and no implicit conversion except **int to double
promotion**: when an arithmetic or comparison operator mixes `int` and
`double`, the `int` side is converted to `double`. An `int` value is also
accepted wherever a `double` is expected (step results, list items, inputs).

The empty list literal `[]` takes its element type from context (a default
value, the other branch of an `if`, or the other side of `+`). Where no
context exists it is a type error.

## 3. Expression grammar

```ebnf
expr        = conditional ;
conditional = "if" expr "then" expr "else" expr
            | fallback [ "?" expr ":" expr ] ;
fallback    = or_expr { "??" or_expr } ;
or_expr     = and_expr { "||" and_expr } ;
and_expr    = rel_expr { "&&" rel_expr } ;
rel_expr    = add_expr [ ( "==" | "!=" | "<" | "<=" | ">" | ">=" | "in" ) add_expr ] ;
add_expr    = mul_expr { ( "+" | "-" ) mul_expr } ;
mul_expr    = unary { ( "*" | "/" | "%" ) unary } ;
unary       = ( "!" | "-" ) unary | postfix ;
postfix     = primary { "." IDENT [ call_args ] | "[" expr "]" } ;
call        = IDENT call_args ;            (* f(a, b) means a.f(b) *)
call_args   = "(" [ arg { "," arg } ] ")" ;
arg         = lambda | expr ;
lambda      = IDENT "=>" expr ;
primary     = literal | call | IDENT | "(" expr ")" | "[" [ expr { "," expr } ] "]" ;
literal     = INT | DOUBLE | STRING | "true" | "false" ;
```

Lexical rules:

* `INT`: decimal digits, e.g. `42`, with no leading zero. In v0.1 an integer
  literal must not exceed 2^53 - 1 so that it is exact on every target. `DOUBLE`: digits with a fraction and/or
  exponent, e.g. `1.5`, `2e3`, `0.25`.
* `STRING`: single or double quoted. Escapes: `\\ \' \" \n \t \r \u{XXXX}`.
* Whitespace is insignificant: spaces, tabs, line feeds and carriage returns. Any
  other space character outside a string, such as a no-break space (U+00A0), is a
  `syntax` problem that names it, also in a type. There are no comments inside
  expressions.
* Keywords: `if then else true false in`.

`if c then a else b` and `c ? a : b` are the same construct. Comparison
operators do not chain (`a < b < c` is an error).

## 4. Operators

| Operator | Operands | Result | Semantics |
|----------|----------|--------|-----------|
| `!x` | bool | bool | |
| `-x` | int, double | same | |
| `a + b` | int, double | numeric | |
| `a + b` | string, string | string | concatenation |
| `a + b` | list<T>, list<T> | list<T> | concatenation |
| `a - b`, `a * b` | int, double | numeric | |
| `a / b` | int, int | int | truncates toward zero; error if `b == 0` |
| `a / b` | double | double | IEEE (may give inf/nan) |
| `a % b` | int, int | int | sign follows `a`; error if `b == 0` |
| `< <= > >=` | numeric or string | bool | strings compare by code point |
| `== !=` | bool, numeric, string | bool | records and lists are not comparable in v0.1 |
| `a in b` | T, list<T> | bool | membership by `==` |
| `a && b`, `a \|\| b` | bool | bool | short-circuit |
| `a ?? b` | json, T | T | fallback: `b` when `a` is null or missing (see 5b) |
| `if c then a else b` | bool, T, T | T | only the chosen branch is evaluated |

Integer overflow is an error on targets that can detect it cheaply and
undefined otherwise; programs must not depend on it.

## 5. Member access and list operations

* `r.field` reads a record field.
* `xs[i]` reads list element `i` (an `int`, zero-based). Out of range is an
  error.

List methods (the `for` family). `x => body` is a lambda whose parameter is
bound to each element in turn; lambdas can read every name in scope but
cannot be stored or returned.

| Method | Result | Meaning |
|--------|--------|---------|
| `xs.map(x => e)` | list<typeof e> | transform each element |
| `xs.filter(x => p)` | list<T> | keep elements where `p` is true |
| `xs.all(x => p)` | bool | true if `p` holds for every element (true for empty) |
| `xs.any(x => p)` | bool | true if `p` holds for some element (false for empty) |
| `xs.sum()` | int or double | sum of a numeric list (0 for empty) |
| `xs.size()` | int | number of elements |

`all` and `any` stop at the first deciding element.

More list helpers:

| Method | Result | Meaning |
|--------|--------|---------|
| `xs.count(x => p)` | int | number of elements where `p` is true |
| `xs.first()`, `xs.last()` | T | first or last element; error if empty |
| `xs.reverse()` | list<T> | elements in reverse order |
| `xs.take(n)`, `xs.skip(n)` | list<T> | the first `n` elements, or everything after them; `n` larger than the list is fine, negative is an error |
| `xs.sort()` | list<T> | ascending; for lists of int, double or string (strings by code point, NaN last) |
| `xs.sort_by(x => key)` | list<T> | ascending by `key`, which must be int, double or string; stable, so equal keys keep their order. Sort descending with `-key` or `.reverse()` |
| `xs.distinct()` | list<T> | drops repeats, keeping the first of each; for lists of bool, int, double or string |
| `xs.min()`, `xs.max()` | int or double | smallest or largest element; error if empty |
| `xs.avg()` | double | arithmetic mean; error if empty |
| `xs.join(sep)` | string | joins a list of strings with `sep` between them |

String helpers. Positions and lengths count characters (Unicode code points),
so `'a😀b'.length()` is 3.

| Method | Result | Meaning |
|--------|--------|---------|
| `s.length()` | int | number of characters |
| `s.upper()`, `s.lower()` | string | changes ASCII letters only; `'straße'.upper()` is `'STRAßE'` |
| `s.trim()` | string | drops leading and trailing ASCII whitespace |
| `s.contains(t)`, `s.starts_with(t)`, `s.ends_with(t)` | bool | substring tests; the empty string is in every string |
| `s.index_of(t)` | int | position of the first `t`, or -1 |
| `s.substring(start)`, `s.substring(start, end)` | string | characters from `start` up to, not including, `end`; out of range is an error |
| `s.replace(from, to)` | string | replaces every `from`, left to right; an empty `from` is an error |
| `s.split(sep)` | list<string> | pieces between each `sep` (`'a,,b'` gives `['a', '', 'b']`); an empty `sep` splits into characters |

Join a list back with `xs.join(sep)`.

Dates and times. A time is an `int` of Unix seconds, so times compare with
`<` and subtract to give seconds. Every helper reads times in UTC, using the
Gregorian calendar for years 0000 to 9999.

| Function | Result | Meaning |
|----------|--------|---------|
| `time(s)` | int | parses ISO 8601: `'2026-12-18'`, `'2026-12-18T09:30'`, `'2026-12-18T09:30:15Z'`, `'2026-12-18T10:30:15+01:00'`; a space may stand for the `T`, no zone means UTC, fractions of a second are dropped; error on anything else |
| `date(t)` | string | `'YYYY-MM-DD'` |
| `datetime(t)` | string | `'YYYY-MM-DDTHH:MM:SSZ'` |
| `year(t)`, `month(t)`, `day(t)` | int | calendar parts (month and day start at 1) |
| `hour(t)`, `minute(t)`, `second(t)` | int | clock parts |
| `weekday(t)` | int | 1 = Monday ... 7 = Sunday |
| `add_days(t, n)` | int | `n` days later (`n` may be negative) |
| `add_months(t, n)` | int | `n` calendar months later; the day is clamped, so Jan 31 plus one month is Feb 28 or 29 |
| `days_between(a, b)` | int | calendar days from `a`'s date to `b`'s; negative if `b` is earlier |

There is no `now()`: rules stay deterministic, and the app passes the current
time as an input, e.g. `"now": "int"`.

## 5.1 Function-call syntax, math and conversions

Every method can also be called as a function with the receiver as the first
argument: `max(a, b)` is `a.max(b)`, `size(xs)` is `xs.size()`, and
`map(xs, x => x * 2)` is `xs.map(x => x * 2)`. Use whichever reads better.

| Function | Result | Notes |
|----------|--------|-------|
| `abs(x)` | int or double | |
| `min(a, b)`, `max(a, b)` | int or double | an int and a double give a double |
| `clamp(x, lo, hi)` | int or double | error if `lo > hi` |
| `floor(x)`, `ceil(x)` | int | error if not finite or beyond 2^53 |
| `round(x)` | int | halves away from zero: `round(2.5) = 3`, `round(-2.5) = -3` |
| `round(x, n)` | double | `n` decimal places (-15..15), computed as `round(x * 10^n) / 10^n` |
| `pow(a, b)` | int or double | int version needs `b >= 0`; doubles work like JavaScript's `Math.pow`, so `pow(1.0, b)` is nan when `b` is nan or infinite |
| `sqrt(x)` | double | error if negative |
| `int(x)` | int | from double (truncates) or string (`'-42'`, no spaces); error if not finite or beyond 2^53 |
| `double(x)` | double | from int or string (`'3.5'`, `'1e3'`, `'.5'`) |
| `string(x)` | string | from bool, int or double; doubles use the shortest text that reads back exactly, formatted like JavaScript (`3.0 -> '3'`, `1e21 -> '1e+21'`) |

The full list of overloads, with error conditions, is in
[`spec/jet.spec.json`](spec/jet.spec.json), and readable in the sandbox's
[Reference](https://hansbinderup.github.io/jet/#reference).

## 5a. Host functions

An application can register its own functions, which rules call like
methods on their first argument:

```json
"valid_email": "email.matches('^[^@]+@[^@]+$')"
```

Each host function is registered with a name and a signature written in the
same type syntax as inputs, e.g. `"string, string -> bool"` or
`"list<Item> -> int"` (record names refer to the program's `types`).

* A program that calls a function that isn't registered, or calls it with
  arguments that don't fit the signature, fails to **load**. Lambdas cannot
  be passed to host functions. `int` arguments promote to `double` as usual.
* Host functions cannot replace built-in methods.
* At evaluation the function receives its arguments as a JSON array and must
  return a JSON value of the declared result type. A wrong result type, or
  an exception from the function, is a runtime error.
* Host functions should be pure. Jet does not guarantee how often or in
  which order they are called beyond left-to-right argument evaluation.

## 5b. The `json` type

`json` holds any JSON value, for data whose shape a program doesn't declare,
typically from a host function such as `fetch(url)`:

```json
"price": "fetch(url).data.items[0].price.as_double()"
```

| Expression | Result | Meaning |
|------------|--------|---------|
| `j.key`, `j['key']` | json | object member; error if `j` is not an object or has no such key |
| `j[i]` | json | array element; error if `j` is not an array or `i` is out of range |
| `j.get('key')` | json | object member, or `null` if missing; error if `j` is not an object |
| `j.has('key')` | bool | true if `j` is an object with that key |
| `j.is_null()` | bool | |
| `j.keys()` | list<string> | object keys, sorted by code point |
| `j.size()` | int | number of array elements or object members |
| `j.as_bool()`, `j.as_int()`, `j.as_double()`, `j.as_string()` | typed | error if the value has another kind (`as_int` accepts whole numbers like `3.0`) |
| `j.as_list()` | list<json> | array elements, so `map`, `filter`, ... work |

`a ?? b` gives a fallback for json data that may be absent. `a` must be
`json`, and `b` decides the result type: `json`, `bool`, `int`, `double` or
`string`. If `a` is `null`, or evaluating it hits a missing key, an index out
of range, or `null` partway along (`j.meta.owner.email` where `owner` is
`null`), the result is `b`. Otherwise it is `a` converted to `b`'s type, which
is an error if the kinds differ (`j.price ?? 0.0` with `"price": "cheap"`).
`b` is only evaluated when it is needed, and `??` binds loosest of all
operators, so `j.qty ?? 1 + 1` is `j.qty ?? (1 + 1)`. Chain it for several
candidates: `j.nickname ?? j.name ?? 'guest'`.

```json
"price": "fetch(url).data.items[0].price ?? 0.0"
```

Everything else stays typed: `j + 1` does not load, but `j.as_int() + 1`
does. `json` inputs and outputs pass JSON through unchanged, and `null` is a
valid `json` input. Any value may be passed to a host function parameter
declared as `json`. Built-in type names (`bool`, `int`, `double`, `string`,
`json`, `list`) cannot be used as record names.

## 6. Errors

* **Load errors** (syntax, unknown name, type mismatch, circular reference)
  are reported when a runtime loads the program, before anything is
  evaluated. The message names the location and the column in the
  expression, e.g. `steps.total, column 12: unknown name 'qty'`.
* **Runtime errors** (division by zero, index out of range, invalid input)
  abort the whole evaluation. Generated code and runtimes throw or return an
  error; they never return partial outputs.

### Validation

Every runtime also has `validate(program)`, for editors and tools that build
rules. Instead of stopping at the first load error it reports all of them,
and it never throws for problems in the program. An empty list means the
program loads. Each problem has the same JSON shape in every runtime:

```json
{ "code": "unknown_field", "message": "Order has no field 'qnty'",
  "path": "steps.total", "line": 1, "column": 29, "hint": "did you mean 'qty'?" }
```

* `path` is where in the program: `program`, `types.Order`, `inputs.flag`,
  `steps.total`, `outputs[1]`.
* `line` and `column` (1-based) point into that expression. Columns count
  characters (Unicode code points), like string positions. They are left out
  when the problem has no position, e.g. a missing key.
* `hint`, when present, suggests a fix. Unknown names, fields, methods, types
  and top-level keys get "did you mean" hints, using the closest known name
  within an edit distance of a third of its length.
* `code` is one of:

| Code | Meaning |
|------|---------|
| `invalid_json` | the text is not JSON |
| `invalid_program` | wrong shape: unknown key, wrong version, bad name, duplicate, missing section |
| `unknown_type` | a type that is neither built in nor in `types` |
| `syntax` | the expression doesn't parse, or it or a type has a space character that isn't plain whitespace |
| `unknown_name`, `unknown_field`, `unknown_method` | the name doesn't exist |
| `type_mismatch` | no overload for these types, a non-bool condition, different branch types, ... |
| `invalid_call` | a call without arguments, or a lambda passed to a host function |
| `not_constant` | an input default that isn't a literal |
| `shadowing` | a lambda parameter that hides another name |
| `cycle` | steps or records that refer to themselves |

Problems are sorted by section (program, types, inputs, steps, outputs), then
path, then position. A step that uses a step or input that failed is not
reported again. A problem in `types` ends the check, since everything after
depends on the records. Of several record cycles, or several unknown top-level
keys, only the first by name is reported. Loading a program throws the first
problem in this order, with every problem attached.

### Limits

Rules are often uploaded at runtime, so no program or input may make a runtime
run out of stack. Nesting is capped at 100 levels (`limits.max_depth` in
[`spec/jet.spec.json`](spec/jet.spec.json)):

* **Expressions.** Each `(...)`, `[...]`, `if`, call argument, lambda body
  and unary operator counts one level, and so does each binary operator,
  `.member` and `[index]` in a chain (`a + b + c` is three levels deep). A
  deeper expression is a `syntax` problem.
* **Types.** `list<...>` nesting, whether declared or produced by a step,
  and records that contain other records. Deeper types are an
  `invalid_program` problem.
* **Input data.** Records can hold lists of themselves, so their data can nest
  without end. Each list and record in an input or a host function result
  counts one level; deeper data is a runtime error.

### Work

A rule always ends, but nested loops multiply: three over the same 1,000 items are a billion rounds, and
`s + s` a few dozen steps in a row is more text than fits in memory. So every evaluation counts its
**work**, and a rule that does more than the limit fails with a runtime error, `the rule does more work
than its limit of 10000000`. The limit is 10,000,000 (`limits.max_work` in
[`spec/jet.spec.json`](spec/jet.spec.json)) unless the app sets another when it loads the rule; see
[Runtime API](#11-runtime-api).

Work is counted the same way in every runtime, so a rule fails with the same inputs everywhere:

| What | Work |
|------|------|
| Each time the lambda of `map`, `filter`, `all`, `any`, `count` or `sort_by` runs | 1 |
| A list given to any other operator or method, except `xs[i]`, `size`, `first` and `last` | 1 per item |
| Text | 1 per 10 whole characters (`'DK'` is 0, a text of 25 characters 2) |

Text counts for every string given to an operator or method, `json` keys included, for each string in a
`list<string>` given to one, and for each string key of `sort_by`. A few methods count more, as they do more:

* `contains`, `index_of`, `replace` and `split` may compare what they look for at every position, so the
  text of `s` counts again for each 10 whole characters of the text they look for.
* `replace` counts 1 for each replacement, and the text put in. `split` counts 1 for each piece it gives.
  `join` counts the text of the separator again for each item.
* `keys()` counts the keys as a list of strings given to it, `as_list()` 1 per item, and `as_string()` and
  `??` with a string the text of the result.

What leaves the rule counts too, since one list or text can be in it many times: each output, and each
argument of a host function, counts 1 per list item, and its text. In `json`, it is 1 per array element and
object member, and the text of keys and strings. What a host function does itself isn't counted.

Everything else is free: arithmetic, comparisons of numbers, names, fields and the steps themselves. It
is done at most once per round, so it is bounded by the size of the rule. An app that takes rules from
people it doesn't trust should also limit how long their text may be.

`??` doesn't catch this error.

## 7. How operators are defined

Every operator and method is defined once, in
[`spec/jet.spec.json`](spec/jet.spec.json), as a list of overloads:

```json
{ "token": "+", "prec": 4,
  "overloads": [
    { "id": "add_int",       "sig": "int, int -> int" },
    { "id": "add_double",    "sig": "double, double -> double" },
    { "id": "concat_string", "sig": "string, string -> string" },
    { "id": "concat_list",   "sig": "list<T>, list<T> -> list<T>" } ] }
```

* `prec` is the binding strength of a binary operator (higher binds
  tighter). Unary operators bind tighter than every binary operator, and
  `.`, `[]` and calls bind tightest. `"assoc": "none"` forbids chaining
  (`a < b < c`), and `"lazy": true` evaluates the right side only when needed, and `"lazy": "all"` passes every operand unevaluated (`??` uses it to catch missing data on its left).
* `sig` lists parameter types and the result type. `T` and `U` are type
  variables. `fn<A, R>` is a lambda argument taking `A` and returning `R`.
* Overloads are tried in order and the first one that accepts the argument
  types wins. An `int` argument may be promoted to `double`.

Each runtime resolves overloads when it loads a program, so evaluation never
looks at types.

## 8. Inputs and outputs at the boundary

Runtimes take inputs as a JSON object and return outputs as a JSON object
keyed by output name. Inputs are validated against their types
before evaluation: a missing required input or a value of the wrong type is a
runtime error. Unknown input keys and unknown record fields are ignored, so a
caller can send more data than a rule needs. An `int` input must be a whole
number (`3` and `3.0` are both accepted); a `double` input accepts any number.
An int that doesn't fit in 64 bits is an error, never rounded to one that does. A number too large for
a double is infinity or an error, depending on the platform's JSON parser.

## 9. Conformance

`conformance/cases/*.json` holds the shared test suite. Each file is:

```json
{
  "name": "...",
  "program": { ...Jet program... },
  "cases": [
    { "name": "...", "inputs": { ... }, "outputs": { ... } },
    { "name": "...", "inputs": { ... }, "error": true },
    { "name": "...", "inputs_text": "{\"a\": 1", "error": true },
    { "name": "...", "inputs": { ... }, "outputs": { ... }, "work": 12 }
  ]
}
```

`work` is what the case counts as [work](#work): it passes with that as its limit, and fails with one less.

For programs that must fail to load, there is `"compile_error": "substring of the
message"` instead of `cases`. Every runtime must pass every case. Numbers
compare by value, so `3` equals `3.0`.

`spec-examples.json` is generated from the `examples` that every operator and
method carries in `spec/jet.spec.json` (by `generator/spec_examples.py`), so
the examples in the Reference are checked by every runtime.

## 10. Bytecode (optional)

A runtime may also **compile** a program to bytecode: the checked program as
instructions for micro-jet's stack machine, so a device can load it without
parsing or type checking anything. The JSON program stays the source; there
is no way back from bytecode to JSON. Compiling is optional: a runtime that
offers it does so behind an option (`to_bytecode` in Rust, with the crate's
`bytecode` feature, and `jet-cli compile`, built on it; `toBytecode` in
JavaScript and `to_bytecode` in Python, each in its own module;
`jet::to_bytecode` in C++, in its own header; `JetBytecode.ToBytecode` in C#,
`JetBytecode.toBytecode` in Kotlin and `JetBytecode.compile` in Swift, each in its own file;
`JetBytecode.compile` in Dart; micro-jet's own `microjet_compile`).

A compiler must produce bytecode that micro-jet loads and that gives the same
outputs as the JSON program, for every conformance case. It need not produce
the same bytes as another compiler. A program micro-jet can't run (a `json`
value, an overload `spec/micro.json` leaves out, a rule past the limits below)
fails to compile with the code `unsupported`.

### Layout

All numbers are little-endian. A *str* is a u16 byte count and that many bytes
of UTF-8. Type numbers are u32 (see [Types](#types)).

| Bytes | Field |
|---|---|
| 4 | `JETB` |
| u8 | format version, 1 |
| u8 | the code's address mod 8 when it was compiled (0 when compiled to a buffer): a loader places the code at the same address mod 8, so the string literals in it stay 8-byte aligned |
| u16 | 0 |
| u32 | ops hash: FNV-1a 32 of the micro-jet overload ids, comma-separated, in their [numbering](#instructions) |
| u64 | source hash: FNV-1a 64 of the program's JSON text, to find the rule it came from |
| u8 + bytes | the Jet version, `"0.1"` |
| u16 × 5 | records, inputs, outputs, slots, stack size (the most values the stack holds) |
| u32 | main pc: where the steps' code starts |
| u32 | code length in bytes |
| records | each: str name, u16 field count, u16 size in cells, u8 height; each field: str name, u32 type, u16 cell offset; then u32 × size: the type of every cell |
| inputs | each: str name, u32 type, u16 slot, u32 default pc (`0xFFFFFFFF`: required) |
| outputs | each: str name, u32 type, u16 slot |
| hosts | u16 count; each: str name, str signature as registered, u8 parameter count, u32 × count parameter types, u32 result type |
| code | the instructions |
| u32 | CRC-32 (IEEE 802.3, as zlib's `crc32`) of every byte before it |

A loader rejects bytecode whose checksum doesn't match (`invalid_bytecode`),
or whose format or ops hash differs from its own (`unsupported`), and matches
host functions by name and signature text (`invalid_function` when one the
code calls is missing or registered differently). It checks that every count,
index, slot, jump and string stays inside the program. The checksum catches
damage on the way, not bytes made on purpose, so bytecode must come from a
trusted source, unless the loader also verifies the code: the type of every
stack value against each instruction, jumps and loops that agree on every
path, and record layouts. micro-jet does that with `MICROJET_VERIFY`.

### Types

`bool` 1, `int` 2, `double` 3, `string` 4, then the records from 5 in the
order the program declares them. Each `list<…>` around a type adds `0x10000`,
so `list<list<int>>` is `0x20002`. The item of an empty list literal is 0.

A record is laid out flat: its fields in declaration order take one cell
each, except a record field, which takes that record's cells in place. A
record's height is 1 more than the highest of its fields', where a list adds 1
to its item's height and a scalar is 0, capped at the depth limit (100).

### Slots and code

Slots hold the inputs (in declaration order), then the steps, then one per
lambda parameter. The code starts with each input default: its expression, a
`STORE` to the input's slot and `RET`. The steps follow from the main pc, each
in an order where a step comes after the steps it names, ending in a store to
its slot; the code ends with `RET`. Jumps and addresses are u16 offsets from
the start of the code, so code is at most 65,535 bytes.

### Instructions

One byte, then its operands. The overload numbers in `CALL` count the
overloads `spec/micro.json` lists, in the order of `spec/jet.spec.json`.

| # | Instruction | Operands | Effect |
|---:|---|---|---|
| 0 | `RET` | | end of a default or of the program |
| 1 | `TRUE` | | push `true` |
| 2 | `FALSE` | | push `false` |
| 3 | `CONST_I` | i64 | push an int |
| 4 | `CONST_D` | f64 | push a double |
| 5 | `LOAD` | u16 slot | push a slot |
| 6 | `STORE` | u16 slot | pop into a slot |
| 7 | `JUMP` | u16 pc | |
| 8 | `JUMP_IF_FALSE` | u16 pc | pop a bool; jump if false |
| 9 | `AND` | u16 pc | if the top is false, jump (keeping it); else pop it |
| 10 | `OR` | u16 pc | if the top is true, jump (keeping it); else pop it |
| 11 | `TO_DOUBLE` | u16 offset, u8 depth | convert the int (or list of ints, `depth` lists deep) `offset` places below the top to double |
| 12 | `CALL` | u16 overload, u8 argc | pop argc values, push the overload's result |
| 13 | `NOP` | | |
| 14 | `FIELD` | u16 cell | record on top → the value in that cell |
| 15 | `FIELD_REF` | u16 cell | record on top → the record that starts at that cell |
| 16 | `LIST` | u16 n | pop n values, push a list of them |
| 17 | `ITER_BEGIN` | u8 kind | list → list, index, accumulator |
| 18 | `ITER_NEXT` | u16 slot, u16 pc | put the next item in the lambda's slot, or jump when done |
| 19 | `ITER_STEP` | u8 kind, u16 pc | pop the lambda's result into the accumulator, jump back |
| 20 | `ITER_END` | u8 kind, u8 order | list, index, accumulator → the call's result |
| 21 | `CONST_S` | u16 at, u16 pc | push the string stored at `at` (8-byte aligned: i64 length, bytes, NUL), continue at pc |
| 22 | `HOST` | u16 host, u8 argc | call a host function |
| 23 | `STORE_FREE` | u16 slot | `STORE` a step's bool, int or double, and free what the step allocated |
| 24 | `STORE_MOVE` | u16 slot, u8 kind | `STORE` a step's string (kind 0) or list of scalars (kind 1), moved down over what the step allocated |

Overloads take their operands in order, and convert an int where the
signature wants a double with `TO_DOUBLE` first; so do list literals (to
their item type), the branches of `if` (to their joined type), host function
arguments and input defaults. `&&` and `||` are `AND` and `OR` around the
right operand, and `if c then a else b` is `c`, `JUMP_IF_FALSE` to `b`, `a`,
`JUMP` past `b`.

A method with a lambda (`map` 0, `filter` 1, `all` 2, `any` 3, `count` 4,
`sort_by` 5 as `kind`) is a loop:

```
    <list>
    ITER_BEGIN kind
top:
    ITER_NEXT slot, end
    <lambda body>
    ITER_STEP kind, top
end:
    ITER_END kind, order
```

`order` says how `sort_by` compares the keys: 0 as doubles, 1 as ints, 2 as
strings.

## 11. Runtime API

Every runtime offers the same things, under names that fit its language. The
conformance suite uses each of them, so a runtime that lacks one can't pass.

| | JavaScript | Python | C++ | C# | Rust | Kotlin | Swift | Dart |
|---|---|---|---|---|---|---|---|---|
| Load JSON text | `new Program(text)` | `Program(text)` | `Program::parse(text)` | `new JetProgram(text)` | `Program::new(text)` | `JetProgram(text)` | `JetProgram(text)` | `JetProgram(text)` |
| Load parsed JSON | `new Program(object)` | `Program(dict)` | `Program(json)` | `new JetProgram(node)` | `Program::from_value` | `JetProgram(map)` | `JetProgram(object)` | `JetProgram.fromJson(map)` |
| Validate JSON text | `validate(text)` | `validate(text)` | `validate_text(text)` | `JetProgram.Validate(text)` | `validate(text, …)` | `JetProgram.validate(text)` | `JetProgram.validate(text)` | `JetProgram.validate(text)` |
| Validate parsed JSON | `validate(object)` | `validate(dict)` | `validate(json)` | `JetProgram.Validate(node)` | `validate_value` | `JetProgram.validate(map)` | `JetProgram.validate(object)` | `JetProgram.validateJson(map)` |
| Evaluate parsed inputs | `evaluate(object)` | `evaluate(dict)` | `evaluate(json)` | `Evaluate(node)` | `evaluate(&value)` | `evaluate(map)` | `evaluate(object)` | `evaluate(map)` |
| Evaluate JSON text | `evaluate(text)` | `evaluate(text)` | `evaluate_text(text)` | `Evaluate(text)` | `evaluate_text(text)` | `evaluate(text)` | `evaluate(json: text)` | `evaluateText(text)` |
| Input names | `inputNames` | `input_names` | `input_names()` | `InputNames` | `input_names()` | `inputNames` | `inputNames` | `inputNames` |
| Output names | `outputNames` | `output_names` | `output_names()` | `OutputNames` | `output_names()` | `outputNames` | `outputNames` | `outputNames` |
| Limit the [work](#work) | `{ maxWork }` | `max_work=` | `Program(…, max_work)` | `maxWork:` | `with_max_work` | `maxWork =` | `maxWork:` | `maxWork:` |
| Host functions | `{ functions }` | `functions` | `Functions` | `JetFunction` | `Functions` | `JetFunction` | `JetFunction` | `JetFunction` |
| Load error | `JetError` | `JetError` | `Error` | `JetException` | `JetError` | `JetException` | `JetError` | `JetException` |
| Runtime error | `JetRuntimeError` | `JetRuntimeError` | `RuntimeError` | `JetRuntimeException` | `JetRuntimeError` | `JetRuntimeException` | `JetRuntimeError` | `JetRuntimeException` |
| Language version | `VERSION` | `VERSION` | `VERSION` | `JetProgram.Version` | `VERSION` | `JetProgram.VERSION` | `JetProgram.version` | `JetProgram.version` |

* Text and parsed JSON behave the same. Inputs that are not valid JSON, or not
  an object, are a runtime error.
* `evaluate_text` in C++ and Rust returns the outputs as JSON text. Every other
  call returns them parsed.
* Input names come in the order the program declares them, output names in the
  order `outputs` lists them.
* A load error has the `code`, `path`, `line`, `column` and `hint` of the first
  problem `validate` reports, and carries all of them (see
  [Validation](#validation)). Its message starts with where the problem is.
* A loaded program never changes, and evaluating keeps nothing in it. Where a language's
  threads share memory, one program can evaluate on any number of threads at once without a lock,
  while other threads load and validate programs. Host functions run on the thread that calls
  `evaluate`, so a function the app registers must allow that too.

micro-jet has a C API of its own, described in its
[guide](docs/languages/micro.md).
