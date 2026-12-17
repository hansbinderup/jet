# Jet language specification (v0.1, draft)

Jet (JSON Expression Transpiler) describes runtime logic as JSON. A program
declares typed **inputs**, a list of named **steps** (each a small expression
that reads like code), and the **outputs** to return.

v0.1 deliberately covers only the basics: values, arithmetic, comparisons,
conditionals (`if`) and iteration over lists (`for`). Everything else waits
until these are solid on every target.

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
| `steps`   | yes      | Step name to expression string. Evaluated in declaration order. |
| `outputs` | yes      | Names of inputs or steps to return. |

Rules:

* Names match `[A-Za-z_][A-Za-z0-9_]*` and must not be a keyword.
* Input, step and type names share one namespace with no duplicates.
* A step may refer to inputs and to steps declared **before** it. There is no
  recursion and no forward reference, so evaluation order is the declaration
  order and every program terminates.
* A default value is a literal expression (`false`, `0`, `'DK'`, `[]`, ...) of
  the input's type. An input without a default is required.

## 2. Types

| Type        | Values | Notes |
|-------------|--------|-------|
| `bool`      | `true`, `false` | |
| `int`       | 64-bit signed integer | JS target: exact up to 2^53. |
| `double`    | IEEE-754 binary64 | |
| `string`    | UTF-8 text | |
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
            | or_expr [ "?" expr ":" expr ] ;
or_expr     = and_expr { "||" and_expr } ;
and_expr    = rel_expr { "&&" rel_expr } ;
rel_expr    = add_expr [ ( "==" | "!=" | "<" | "<=" | ">" | ">=" | "in" ) add_expr ] ;
add_expr    = mul_expr { ( "+" | "-" ) mul_expr } ;
mul_expr    = unary { ( "*" | "/" | "%" ) unary } ;
unary       = ( "!" | "-" ) unary | postfix ;
postfix     = primary { "." IDENT [ call_args ] | "[" expr "]" } ;
call_args   = "(" [ arg { "," arg } ] ")" ;
arg         = lambda | expr ;
lambda      = IDENT "=>" expr ;
primary     = literal | IDENT | "(" expr ")" | "[" [ expr { "," expr } ] "]" ;
literal     = INT | DOUBLE | STRING | "true" | "false" ;
```

Lexical rules:

* `INT`: decimal digits, e.g. `42`. In v0.1 an integer literal must not
  exceed 2^53 - 1 so that it is exact on every target. `DOUBLE`: digits with a fraction and/or
  exponent, e.g. `1.5`, `2e3`, `0.25`.
* `STRING`: single or double quoted. Escapes: `\\ \' \" \n \t \r \u{XXXX}`.
* Whitespace is insignificant. There are no comments inside expressions.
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

## 6. Errors

* **Compile errors** (syntax, unknown name, type mismatch) are reported by
  the compiler with the step name and the column in the expression.
* **Runtime errors** (division by zero, index out of range, invalid input)
  abort the whole evaluation. Generated code and runtimes throw or return an
  error; they never return partial outputs.

## 7. Intermediate representation (IR)

The compiler is the only component that parses Jet. It emits a typed IR as
JSON that generators and runtimes consume. All names are resolved, all types
are explicit, and int-to-double promotion is an explicit node, so a runtime
never needs to infer anything.

### 7.1 Types in IR

```json
"bool" | "int" | "double" | "string"
{ "list": <type> }
{ "record": "Order" }
```

### 7.2 Program

```json
{
  "jet_ir": 1,
  "records": { "Order": [ { "name": "price", "type": "double" }, { "name": "qty", "type": "int" } ] },
  "inputs":  [ { "name": "is_member", "type": "bool", "default": <expr> } ],
  "steps":   [ { "name": "total", "type": "double", "expr": <expr> } ],
  "outputs": [ { "name": "fee", "type": "int" } ]
}
```

`default` is omitted for required inputs.

### 7.3 Expressions

Every node is an object with `k` (kind) and `t` (its type).

| `k` | Fields | Meaning |
|-----|--------|---------|
| `lit` | `v` | literal bool, int, double or string |
| `list` | `items` | list literal |
| `input` | `name` | read an input |
| `step` | `name` | read an earlier step |
| `local` | `name` | read a lambda parameter |
| `field` | `obj`, `name` | record field |
| `index` | `obj`, `index` | list element |
| `to_double` | `arg` | int to double promotion |
| `unary` | `op`, `arg` | `op` is `!` or `neg` |
| `binary` | `op`, `l`, `r` | `op` is one of `+ - * / % < <= > >= == !=`; both operands have the same type, `+` on strings/lists is concatenation |
| `and`, `or` | `l`, `r` | short-circuit logic |
| `cond` | `c`, `a`, `b` | if/then/else |
| `in` | `l`, `r` | membership |
| `map`, `filter`, `all`, `any` | `src`, `var`, `body` | list iteration |
| `sum`, `size` | `src` | list aggregation |

The IR is stable within a major `jet_ir` version. Runtimes must reject an IR
with an unknown major version.

## 8. Inputs and outputs at the boundary

Generated code and runtimes take inputs as a JSON object and return outputs as
a JSON object keyed by output name. Inputs are validated against their types
before evaluation: a missing required input or a value of the wrong type is a
runtime error. Unknown input keys and unknown record fields are ignored, so a
caller can send more data than a rule needs. An `int` input must be a whole
number (`3` and `3.0` are both accepted); a `double` input accepts any number.

## 9. Conformance

`conformance/cases/*.json` holds the shared test suite. Each file is:

```json
{
  "name": "...",
  "program": { ...Jet program... },
  "cases": [
    { "name": "...", "inputs": { ... }, "outputs": { ... } },
    { "name": "...", "inputs": { ... }, "error": true }
  ]
}
```

or, for programs that must not compile, `"compile_error": "substring of the
message"` instead of `cases`. Every generator and every runtime must pass
every case. Numbers compare by value, so `3` equals `3.0`.
