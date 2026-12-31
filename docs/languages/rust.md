# Jet for Rust

A single source file, `jet.rs`, packaged as the crate
[`jet-lang-runtime`](https://crates.io/crates/jet-lang-runtime). No
dependencies: inputs and outputs are JSON text or `Json` values, so it works
next to [any JSON library](#with-your-own-json-library). Rust 1.70+, no
`unsafe`.

## Install

```sh
cargo add jet-lang-runtime
```

```rust
use jet_lang_runtime::{Json, Program, JetError, JetRuntimeError};
```

Without crates.io, download
[`jet.rs`](https://github.com/hansbinderup/jet/releases/latest/download/jet.rs)
from the latest release and add it to your crate as a module (`mod jet;`).

## Load and evaluate

```rust
// Load once: parses and type-checks the rules. Takes JSON text (or a Json value, see below).
let rules = Program::new(&std::fs::read_to_string("shipping.jet.json")?)?;

// Evaluate as often as you like. Inputs are a JSON object; so are the outputs.
let inputs = Json::object([("orders", Json::Array(vec![])), ("country", "DK".into())]);
let out = rules.evaluate(&inputs)?;   // {"fee":39,"total":0.0}
let fee = out["fee"].as_f64();

// The same with JSON text in and out.
let text = rules.evaluate_text(r#"{ "orders": [], "country": "DK" }"#)?;
```

> [!WARNING]
> `Program::new` returns `Err(JetError)` if the rule is broken, and `evaluate` and `evaluate_text`
> return `Err(JetRuntimeError)` if the inputs are bad. The `?` above passes them up;
> [Errors](#errors) shows what to do with each.

Each call returns what it was given: `evaluate` takes and returns values,
`evaluate_text` JSON text. If your inputs are text already, use `evaluate_text`:
it reads them straight into the rule's types, which is faster than parsing them
first. `Program::from_value(&value, &functions)` loads a program that is
already a `Json`. `rules.input_names()` and `rules.output_names()` list what the
program expects and returns.

A `Program` never changes after loading and is `Send + Sync`, so one instance
(in an `Arc`, or a `static`) can evaluate on many threads at once.

## JSON values

`Json` holds inputs and outputs. It is an enum:

| JSON | `Json` |
|---|---|
| `null` | `Null` |
| `true`, `false` | `Bool(bool)` |
| a whole number | `Int(i64)` |
| any other number | `Double(f64)` |
| a string | `String(String)` |
| an array | `Array(Vec<Json>)` |
| an object | `Object(Object)` |

An `Object` keeps the order of its members, so outputs come back in the order
the program lists them, and records in the order of their fields.

```rust
use jet_lang_runtime::{Json, Object};

let mut order = Object::new();
order.insert("sku", "A-100");                     // anything a Json can be made from
order.insert("price", 19.95);
let orders = Json::from(vec![order]);

let price = orders[0]["price"].as_f64();          // Some(19.95); as_str() would be None
if let Some(note) = orders[0].get("note") {       // None if there is no such member
    println!("{note}");
}
for (key, value) in orders[0].as_object().into_iter().flat_map(|o| o.iter()) {
    println!("{key} = {value}");
}
```

`Json::parse(text)` reads JSON text, and `to_string()` writes it. Text that isn't
JSON, or that nests more than 512 levels deep, is an `Err(JsonError)`. Indexing
an element or member that isn't there gives `Json::Null`.

### With your own JSON library

Text works with any library: give `evaluate_text` what yours writes, and let it
parse what comes back. With serde_json, for example:

```rust
let out: serde_json::Value = serde_json::from_str(&rules.evaluate_text(&inputs.to_string())?)?;
```

[This example](../../examples/serde-json/main.rs) does the same with structs of your own. It also has
[a mapping](../../examples/serde-json/jet_serde.rs) you can copy into your app, which
converts the values directly instead of going through text. That is a little
faster for small inputs. For long lists, text is the faster way.

## Errors

Only loading and evaluating can fail. The other examples on this page pass the
errors up with `?` to stay short.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `Program::new` | The rule is wrong: bad syntax, an unknown name, a type mismatch | Reject the rule, report the message and keep the version you have |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: one is missing, a division by zero, a host function failed | Fail this call only. The program is fine for the next one |

Both error types implement `std::error::Error`, so `?` works with
`Box<dyn Error>`, `anyhow` and friends. Bad rules and bad input come back as
these errors, never as a panic.

```rust
// Loading: the rule is wrong. Reject it and keep the version you have.
match Program::new(&text) {
    Ok(program) => rules = program,
    Err(e) => report(&e.message),   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
match rules.evaluate(&inputs) {
    Ok(out) => use_outputs(out),
    Err(e) => report(&e.message),   // division by zero
}
```

In code, match on the error's `code`, not on its message, which can change in any
release. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) has a cache that keeps the old version when a new one
fails to load.

## Validating rules in an editor

`validate` checks a program and returns every problem instead of stopping at
the first, so a rule builder can underline them all at once. It takes the same
`functions` as `Program::with_functions`.

```rust
use jet_lang_runtime::{validate, Functions};

let problems = validate(&rules_json, &Functions::new())?;   // empty when the rules are fine
// [Problem { code: "unknown_field", message: "Order has no field 'qnty'", path: "steps.total",
//            line: Some(1), column: Some(29), hint: Some("did you mean 'qty'?") }]
```

Problems in the rules never make `validate` fail. Only a bug in the app does: a
host function whose signature names a record type the rules don't declare.

A `JetError` from loading carries the same fields (`code`, `path`, `line`,
`column`, `hint`) plus `problems`, the full list. [Problem codes](../../SPEC.md#problem-codes)
lists the codes.

## Your own functions

Build `Functions` and pass them when loading. Each function has a name, a signature and a
closure that takes the arguments as a slice of `Json` values and returns a `Json`
of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```rust
use jet_lang_runtime::{Functions, Program};
use regex::Regex;

let functions = Functions::builder()
    .add("matches", "string, string -> bool", |a| {
        let re = Regex::new(a[1].as_str().unwrap_or_default())?;
        Ok(re.is_match(a[0].as_str().unwrap_or_default()).into())
    })
    .add("lookup", "string -> json", move |a| Ok(cache.get(a[0].as_str().unwrap_or_default())))
    .build()?;

let rules = Program::with_functions(&rules_json, &functions)?;
```

| When | What fails | You get |
|---|---|---|
| You register it (`build`) | A name built into Jet, or a signature it can't read | `JetError`, `invalid_function` |
| A rule loads | A call with the wrong argument types | `JetError` |
| A rule runs | The function returned an error | `JetRuntimeError` |

Return a `JetRuntimeError` yourself to choose the exact message.

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

Closures must be `Send + Sync`, since the program they belong to is.

## Compiling rules for micro-jet

`to_bytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a server in Rust can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is behind the crate's `bytecode` feature, so an app that only evaluates
> rules doesn't build it.

```sh
cargo add jet-lang-runtime --features bytecode
```

```rust
use jet_lang_runtime::{to_bytecode, to_bytecode_with, BytecodeOptions, Target};

// For microjet_load_bytecode on the device
let bytes = to_bytecode(&source)?;

// With host functions, and for a device built with fewer features
let small = to_bytecode_with(&source, &BytecodeOptions {
    functions: Some(&functions),
    target: Target::NUMERIC,
})?;
```

The **target** is the micro-jet build of your devices. Use a preset (full, the
default, numeric or minimal) or one with changes: `let mut target = Target::FULL;`,
then `target.strings = false;`. Leave out an option with `..Default::default()`.

[Bytecode](bytecode.md) covers the rest: host functions, errors, and loading on the
device.

## Types at the boundary

| Jet | JSON in | Rust out |
|---|---|---|
| `bool` | `true` / `false` | `Json::Bool` |
| `int` | a whole number (64-bit), such as `3` or `3.0` | `Json::Int` |
| `double` | any number | `Json::Double` |
| `string` | a string | `Json::String` |
| `list<T>` | an array | `Json::Array` |
| record | an object with the declared fields | `Json::Object` |
| `json` | any JSON value, `null` included | as is |

* Inputs with a default (`"bool = false"`) may be left out.
* Strings count Unicode code points, so `'😀'.length()` is 1, not its 4 bytes.
* An `int` that overflows 64 bits is an error.
* A `double` can be NaN or infinite (`0.0 / 0.0`). JSON text has no way to write
  that, so it becomes `null` there.
