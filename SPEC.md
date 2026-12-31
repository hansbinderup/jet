# Jet language specification (version 1)

Jet (JSON Expression Transpiler) describes runtime logic as JSON. A program
declares typed **inputs**, a list of named **steps** (each a small expression
that reads like code), and the **outputs** to return.

The language covers arithmetic, comparisons, conditionals (`if`), lists and
records, strings, dates, untyped `json` data, and functions your app registers.
A program can't loop forever or read anything but its inputs and what those
functions return. Every runtime gives the same answer.

Try everything here in the **[Jet sandbox](https://hansbinderup.github.io/jet/#sandbox)**,
which runs the JavaScript runtime in the browser:

* [Reference](https://hansbinderup.github.io/jet/#reference) lists every
  operator and function with its signatures, generated from
  [`spec/jet.spec.json`](spec/jet.spec.json), so it always matches the
  runtimes. Link one entry with `#reference/<name>`, e.g.
  [`#reference/sort_by`](https://hansbinderup.github.io/jet/#reference/sort_by).
* The [examples](https://hansbinderup.github.io/jet/#examples) are worked rules that you
  can edit and share; their sources are in [`demo/examples/`](demo/examples).
* The sandbox edits a rule as JSON or as a
  [form](https://hansbinderup.github.io/jet/#build), which shows each step's
  value or error as you type.

## 1. Program format

A program is a JSON object, conventionally stored as `*.jet.json`:

```json
{
  "jet": "1",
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
| `jet`     | yes      | Language version. Must be `"1"`, see below. |
| `description` | no   | A text for people. Runtimes ignore it. |
| `types`   | no       | Named record types: name to `{ field: type }`. |
| `inputs`  | no       | Input name to type string, optionally `type = default`. |
| `steps`   | yes      | Step name to expression string. |
| `outputs` | yes      | Names of inputs or steps to return. |

Any other key is an error, so a misspelled one is never silently ignored.

The language version is the major version of Jet: every 1.x runtime reads
rules that say `"1"`, and a rule keeps its meaning in all of them. A 1.x
release can add functions without changing it. A runtime that is too old for
a function a rule calls refuses to load the rule, with `unknown_method`. The
value is the text `"1"`; `"1.0"`, `"1.2"` and the number `1` are errors.

Rules:

* Names match `[A-Za-z_][A-Za-z0-9_]*` and must not be a keyword.
* `null`, `and`, `or`, `not` and `let` are reserved, so that a later version can
  give them a meaning. An input, step, type, lambda parameter or host function
  can't have one of these names. Record fields and JSON keys can, as in
  `order.not`.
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

* `INT`: decimal digits, e.g. `42`, with no leading zero. An integer
  literal must not exceed 2^53 - 1 so that it is exact on every target. `DOUBLE`: digits with a fraction and/or
  exponent, e.g. `1.5`, `2e3`, `0.25`.
* `STRING`: single or double quoted. Escapes: `\\ \' \" \n \t \r \u{XXXX}`.
* Whitespace is insignificant: spaces, tabs, line feeds and carriage returns. Any
  other space character outside a string, such as a no-break space (U+00A0), is a
  `syntax` problem that names it, also in a type. There are no comments inside
  expressions.
* Keywords: `if then else true false in`. Reserved words, see [the rules](#1-program-format): `null and or not let`.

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
| `a % b` | double | double | sign follows `a`, like C's `fmod`; nan if `b == 0` |
| `< <= > >=` | numeric or string | bool | strings compare by code point |
| `== !=` | bool, numeric, string | bool | records and lists are not comparable |
| `a in b` | T, list<T> | bool | membership by `==` |
| `a && b`, `a \|\| b` | bool | bool | short-circuit |
| `a ?? b` | json, T | T | fallback: `b` when `a` is null or missing (see 5b) |
| `if c then a else b` | bool, T, T | T | only the chosen branch is evaluated; an int and a double branch give a double |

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
| `xs.min()`, `xs.max()` | int or double | smallest or largest element; of `0.0` and `-0.0`, which are equal, the first; error if empty |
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
| `min(a, b)`, `max(a, b)` | int or double | an int and a double give a double; of `0.0` and `-0.0`, which are equal, the first |
| `clamp(x, lo, hi)` | int or double | `x` itself if it equals `lo` or `hi`, so `-0.0` stays `-0.0` with a `lo` of `0.0`; error if `lo > hi` |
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
* Host functions cannot replace built-in methods. Registering one with a
  built-in's name, a name that isn't valid or a bad signature is a load error
  (`invalid_function`) at that moment, before any program loads. So an app
  finds out at startup when a new Jet version takes a name it uses.
* A record name in a signature is checked when a program loads. micro-jet, where
  the app passes a fixed table, checks everything then.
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

`a ?? b` gives a fallback for json data that may be absent. `a` must be `json`,
and `b` decides the result type: `json`, `bool`, `int`, `double` or `string`.

| `a` | Result |
|---|---|
| `null` | `b` |
| hits a missing key, an index out of range, or `null` partway along, as in `j.meta.owner.email` where `owner` is `null` | `b` |
| a value that fits `b`'s type | `a`, as that type |
| a value of another kind, as in `j.price ?? 0.0` with `"price": "cheap"` | an error |

* `b` is only evaluated when it is needed.
* `??` binds loosest of all operators, so `j.qty ?? 1 + 1` is `j.qty ?? (1 + 1)`.
* Chain it for several candidates: `j.nickname ?? j.name ?? 'guest'`.

```json
"price": "fetch(url).data.items[0].price ?? 0.0"
```

Everything else stays typed:

* `j + 1` does not load, but `j.as_int() + 1` does.
* `json` inputs and outputs pass JSON through unchanged, and `null` is a valid
  `json` input.
* A host function parameter declared as `json` takes any value.
* The built-in type names (`bool`, `int`, `double`, `string`, `json`, `list`)
  cannot be used as record names.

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
| `invalid_program` | wrong shape: unknown key, wrong version, bad or reserved name, duplicate, missing section |
| `unknown_type` | a type that is neither built in nor in `types` |
| `syntax` | the expression doesn't parse, a lambda parameter is a reserved word, or the expression or a type has a space character that isn't plain whitespace |
| `unknown_name`, `unknown_field`, `unknown_method` | the name doesn't exist |
| `type_mismatch` | no overload for these types, a non-bool condition, different branch types, ... |
| `invalid_call` | a call without arguments, or a lambda passed to a host function |
| `not_constant` | an input default that isn't a literal |
| `shadowing` | a lambda parameter that hides another name |
| `cycle` | steps or records that refer to themselves |
| `invalid_function` | a host function with a bad name or signature, or a built-in's name |
| `unsupported` | micro-jet, or the target the rule is compiled for, can't run something the rule uses |

Codes are part of Jet's promise of compatibility: in every 1.x release a
problem keeps its `code` and its `path`, `line` and `column` keep their
meaning. A release may add codes, so treat one you don't know as a rule that
doesn't load. The texts, `message` and `hint` here and the message of a runtime
error, are for people and can change in any release. Don't match on them in an app.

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

* `prec` is the binding strength of a binary operator (higher binds tighter).
  Unary operators bind tighter than every binary operator, and `.`, `[]` and
  calls bind tightest.
* `"assoc": "none"` forbids chaining (`a < b < c`).
* `"lazy": true` evaluates the right side only when needed. `"lazy": "all"`
  passes every operand unevaluated, which `??` uses to catch missing data on
  its left.
* `sig` lists parameter types and the result type. `T` and `U` are type
  variables. `fn<A, R>` is a lambda argument taking `A` and returning `R`.
* Overloads are tried in order and the first one that accepts the argument
  types wins. An `int` argument may be promoted to `double`.

Each runtime resolves overloads when it loads a program, so evaluation never
looks at types.

## 8. Inputs and outputs at the boundary

Runtimes take inputs as a JSON object and return outputs as a JSON object
keyed by output name. Inputs are checked against their types before evaluation:

| Input | Result |
|---|---|
| missing, and without a default | runtime error |
| a value of the wrong type | runtime error |
| a key or record field the program doesn't declare | ignored, so a caller can send more than a rule needs |
| `3` or `3.0` for an `int` | accepted: a whole number |
| an `int` that doesn't fit in 64 bits | runtime error, never rounded to one that does |
| any number for a `double` | accepted |
| a number too large for a `double` | infinity or an error, depending on the platform's JSON parser |
| `-0` for a `double` | may lose its sign, because some parsers read it as an int; `-0.0` keeps it |

A `double` output can be nan or infinite (`0.0 / 0.0`), which JSON can't hold.
Read as a value, it stays nan or infinite, and your JSON library decides how to
write it. Where Jet writes the JSON text itself, it becomes `null`:

| Runtime | Writes JSON text with |
|---|---|
| C++, Rust | `evaluate_text` |
| Kotlin | `JetJson.stringify` |
| Swift | `json` |
| micro-jet, jet-cli | every output they write as JSON |

## 9. Conformance

`conformance/cases/*.json` holds the shared test suite. Each file is:

```json
{
  "name": "...",
  "program": { ...Jet program... },
  "cases": [
    { "name": "...", "inputs": { ... }, "outputs": { ... } },
    { "name": "...", "inputs": { ... }, "error": true },
    { "name": "...", "inputs_text": "{\"a\": 1", "error": true }
  ]
}
```

or, for programs that must fail to load, `"compile_error": "substring of the
message"` instead of `cases`. Every runtime must pass every case. Numbers
compare by value, so `3` equals `3.0`.

`spec-examples.json` is generated from the `examples` that every operator and
method carries in `spec/jet.spec.json` (by `generator/spec_examples.py`), so
the examples in the Reference are checked by every runtime.

## 10. Bytecode (optional)

A runtime may also **compile** a program to bytecode: the checked program as
instructions for micro-jet's stack machine, so a device can load it without
parsing or type checking anything. The JSON program stays the source; there
is no way back from bytecode to JSON.

> [!NOTE]
> Compiling is optional. Only an app that prepares rules for micro-jet needs
> it, so runtimes keep the compiler apart from the rest, and an app that only
> evaluates rules doesn't carry it.
> [Compile from your server](docs/languages/bytecode.md#compile-from-your-server)
> has the call for each language.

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
| u8 + bytes | the language version, `"1"` |
| u16 × 5 | records, inputs, outputs, slots, stack size (the most values the stack holds) |
| u32 | main pc: where the steps' code starts |
| u32 | code length in bytes |
| records | each: str name, u16 field count, u16 size in cells, u8 height; each field: str name, u32 type, u16 cell offset; then u32 × size: the type of every cell |
| inputs | each: str name, u32 type, u16 slot, u32 default pc (`0xFFFFFFFF`: required) |
| outputs | each: str name, u32 type, u16 slot |
| hosts | u16 count; each: str name, str signature as registered, u8 parameter count, u32 × count parameter types, u32 result type |
| code | the instructions |
| u32 | CRC-32 (IEEE 802.3, as zlib's `crc32`) of every byte before it |

A loader checks the file before it uses any of it:

| Check | Fails with |
|---|---|
| The checksum matches | `invalid_bytecode` |
| Every count, index, slot, jump and string stays inside the program | `invalid_bytecode` |
| The format and ops hash are its own | `unsupported` |
| Every host function the code calls is registered, with the same name and signature text | `invalid_function` |

> [!WARNING]
> The checksum catches damage on the way, not bytes made on purpose, so
> bytecode must come from a trusted source, unless the loader also verifies
> the code. micro-jet does that with `MICROJET_VERIFY`: it checks the type of
> every stack value against each instruction, that jumps and loops agree on
> every path, and record layouts.

### Types

| Type | Number |
|---|---|
| `bool` | 1 |
| `int` | 2 |
| `double` | 3 |
| `string` | 4 |
| records | from 5, in the order the program declares them |
| `list<…>` | adds `0x10000` for each list, so `list<list<int>>` is `0x20002` |
| the item of an empty list literal | 0 |

A record is laid out flat: its fields in declaration order take one cell
each, except a record field, which takes that record's cells in place. A
record's height is 1 more than the highest of its fields', where a list adds 1
to its item's height and a scalar is 0, capped at the depth limit (100).

### Slots and code

Slots hold the inputs (in declaration order), then the steps, then one per
lambda parameter. The code has three parts:

1. Each input default: its expression, a `STORE` to the input's slot and `RET`.
2. From the main pc, the steps, each after the steps it names and ending in a
   store to its slot.
3. `RET`.

Jumps and addresses are u16 offsets from the start of the code, so code is at
most 65,535 bytes.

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

Overloads take their operands in order.

* **Int to double:** where a double is wanted, `TO_DOUBLE` converts an int first.
  That goes for the operands of an overload, list literals (to their item
  type), the branches of `if` (to their joined type), host function arguments
  and input defaults.
* **`&&` and `||`** are `AND` and `OR` around the right operand.
* **`if c then a else b`** is `c`, `JUMP_IF_FALSE` to `b`, `a`, `JUMP` past `b`.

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
| Host functions | `Functions` | `Functions` | `Functions` | `JetFunctions` | `Functions` | `JetFunctions` | `JetFunctions` | `JetFunctions` |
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
