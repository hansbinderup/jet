---
name: jet-rules
description: Write, explain, fix or review Jet rules (*.jet.json programs with inputs, steps and outputs). Use when someone describes logic in words and wants it as a Jet rule, or when a Jet rule fails to load or gives the wrong result. Also when adding Jet to a C++ or Rust app that uses a JSON library.
---

# Writing Jet rules

Jet describes logic as JSON: typed **inputs**, named **steps** (each a short
expression that reads like code) and the **outputs** to return. A device or
app loads the rule at runtime and evaluates it.

The source of truth is [SPEC.md](../../../SPEC.md). Read the relevant section
when a question goes beyond this page. The live
[sandbox reference](https://hansbinderup.github.io/jet/#reference) lists every
operator and function, generated from `spec/jet.spec.json`, and
`demo/examples/*.json` holds worked examples.

## Workflow

1. **Pin down the contract.** Decide the inputs (names and types), what the
   caller wants back (outputs), and the cases at the edges (empty lists,
   missing data, ties, boundaries such as "at least" vs "more than"). If the
   description leaves one open, choose the likely reading and say so.
2. **Write the rule.** Small named steps, one idea each, beat one long
   expression: the sandbox shows every step's value, so names make the rule
   easy to check.
3. **Check it.** From the repository root:

   ```sh
   node .claude/skills/jet-rules/scripts/check.mjs rule.jet.json inputs.json
   ```

   It reports every load problem (with code, position and a "did you mean"
   hint), evaluates the inputs, and prints a sandbox link that opens the rule
   and inputs ready to edit. Add `--sandbox-functions` for rules that use the
   sandbox's `matches` and `fetch`, or `--functions sigs.json` (an object such
   as `{ "lookup": "string -> json" }`) for the app's own host functions. Run
   it on a few inputs, including the edge cases from step 1.
   To keep those examples as tests, save them in `rule.jet.test.json` for
   `jet-cli test` (format in [jet-cli.md](../../../docs/tools/jet-cli.md#test-rules)).
4. **Hand it over** with the rule, the outputs for the sample inputs, and the
   sandbox link.

## Program shape

```json
{
  "jet": "1",
  "description": "Shipping fee for an order basket",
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

* `jet` (must be `"1"`), `steps` and `outputs` are required; `types`,
  `inputs` and `description` are optional. No other top-level keys.
* Types: `bool`, `int`, `double`, `string`, `json`, `list<T>`, and record
  names from `types`. An input default is a literal after `=`
  (`"int = 0"`, `"list<string> = []"`). Inputs without one are required.
* Names match `[A-Za-z_][A-Za-z0-9_]*`; inputs, steps and types share one
  namespace. Keywords (`if then else true false in`) can't be names.
  `null and or not let` are reserved: only record fields and JSON keys may use them.
* Steps may refer to each other in any order; cycles are load errors.
* `outputs` lists names of steps or inputs.

## Expressions at a glance

| Need | Write |
|---|---|
| Conditional | `if c then a else b` or `c ? a : b` (the `else` is required) |
| Logic | `&&`, `\|\|`, `!`, `x in ['a', 'b']` |
| Arithmetic | `+ - * / %`, list `+` list, string `+` string |
| Loop over a list | `xs.map(x => ...)`, `filter`, `all`, `any`, `count(x => p)` |
| Aggregate | `sum()`, `avg()`, `min()`, `max()`, `size()` |
| Order and pick | `sort()`, `sort_by(x => key)`, `reverse()`, `first()`, `last()`, `take(n)`, `skip(n)`, `distinct()`, `xs[i]` |
| Strings | `length upper lower trim contains starts_with ends_with index_of substring replace split`, `xs.join(sep)` |
| Math | `abs min max clamp floor ceil round round(x, n) pow sqrt` |
| Conversions | `int(x)`, `double(x)`, `string(x)` |
| Dates (int Unix seconds, UTC) | `time('2026-12-18T09:30Z')`, `date datetime year month day hour minute second weekday add_days add_months days_between` |
| Untyped data (`json`) | `j.key`, `j['key']`, `j[0]`, `get has keys size is_null`, `as_int()` etc., `as_list()`, fallback `j.price ?? 0.0` |
| App functions | `email.matches('^.+@')`, registered by the host app with a signature |

Every function works both ways: `max(a, b)` is `a.max(b)`, `size(xs)` is
`xs.size()`. Use whichever reads better.

## Mistakes to avoid

* **Integer division truncates.** `7 / 2` is `3`. Write `7 / 2.0` or
  `double(a) / b` for a fraction. `int` promotes to `double` only when the
  other side is a `double`.
* **No null and no `now()`.** Optional values use input defaults; only
  `json` values can be null or missing, and `??` handles those. Pass the
  current time as an input (`"now": "int"`) so rules stay deterministic.
* **`json` must be converted before use.** `j.qty + 1` doesn't load;
  `j.qty.as_int() + 1` or `(j.qty ?? 0) + 1` does. `??` binds loosest, so
  `j.qty ?? 1 + 1` means `j.qty ?? (1 + 1)`.
* **Both branches of `if` need the same type.** `if c then 1 else 2.5` is
  fine (int promotes), `if c then 1 else 'none'` is not.
* **Comparisons don't chain.** Write `lo <= x && x <= hi`, not
  `lo <= x <= hi`.
* **Lambda parameters can't reuse a name** of an input, step or outer lambda
  parameter (`shadowing`). Pick short distinct names such as `o`, `it`, `s`.
* **`[]` needs a type from context** (a default, the other `if` branch, or the
  other side of `+`).
* **Lists and records aren't comparable** with `==`; compare fields or use
  `in`, `all`, `any`.
* **Quotes:** expressions live inside JSON strings, so use single quotes for
  Jet strings: `"country == 'DK'"`. There are no comments inside expressions;
  put explanations in `description` or step names.
* **Host functions** must be registered by the app (check what it provides),
  can't take lambdas, and can't replace built-ins.

## Adding Jet to a C++ or Rust app

These runtimes have their own JSON type, so an app that already uses a JSON
library converts at the boundary. Check which library it uses, and consider
adding a direct mapping once instead of converting by hand at every call:

* **nlohmann/json:** copy
  [`jet_nlohmann.hpp`](../../../examples/nlohmann-json/jet_nlohmann.hpp). Then
  `j.get<jet::Json>()` and `nlohmann::json(outputs)` just work.
* **serde_json:** copy [`jet_serde.rs`](../../../examples/serde-json/jet_serde.rs),
  and use `to_jet(&inputs)` and `from_jet(outputs)`.
* **Another library:** write the same mapping, with those files as the model.

The mapping suits small inputs and host functions. For long lists (thousands
of items), or for inputs that are JSON text already, `evaluate_text` is faster:
it takes and returns text. The `main` file next to each mapping shows both ways.

## Fixing a rule that fails

Load problems carry a `code` (`syntax`, `unknown_name`, `unknown_field`,
`unknown_method`, `type_mismatch`, `shadowing`, `cycle`, ...), a `path` such
as `steps.total`, a line and column inside that expression, and often a
`hint`. Start from the first problem in `types` or `inputs`: a later step that
uses a broken one isn't reported again. Runtime errors (division by zero,
index out of range, `first()` of an empty list, a missing required input)
stop the whole evaluation; guard them with `if xs.size() > 0 then ... else ...`
or a default.
