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

Loading and evaluating are the only calls that can fail. The examples on this
page pass the errors up with `?` to stay short; in your app, decide what each one means.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `Program::new` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. In code, use the error's code: the texts can change in any release. |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function failed | Fail this call only. The program is fine and can evaluate the next inputs. |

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

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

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
`column`, `hint`) plus `problems`, the full list. The codes are listed in
[SPEC.md](../../SPEC.md#validation).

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

Mistakes surface as early as they can:

* **When you register it:** `build` checks the names and signatures. A name that is built into Jet, or a
  signature it can't read, is a `JetError` with the code `invalid_function`.
* **When a rule loads:** calls are checked against the signatures, so one with
  the wrong argument types is rejected before anything runs.
* **When a rule runs:** an error the function returns fails the call with a
  `JetRuntimeError` ("matches() failed: ..."). Return a `JetRuntimeError`
  yourself to choose the exact message.

[Errors](#errors) shows how to handle both.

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

* **Host functions:** pass them as the devices register them, with the same
  signatures. They are never called.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or one with changes: `let mut target = Target::FULL;`,
  then `target.strings = false;`. Leave out an option with `..Default::default()`.
* **Errors:** returns a `JetError`, as loading does. The code is `unsupported`
  when the device can't run the rule: it uses a `json` value, or a feature the
  target leaves out, which the message names.
* **Release:** compile for the micro-jet release your devices run. They refuse
  bytecode from another one.

Every runtime writes the same bytes. [Bytecode](bytecode.md) covers loading them
on the device.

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

Inputs with a default (`"bool = false"`) may be left out. Strings count Unicode
code points, as in every Jet runtime, so `'😀'.length()` is 1 although it is 4
bytes in UTF-8. Integer overflow beyond 64 bits is an error. A `double`
output, or argument of a host function, can be NaN or infinite (`0.0 / 0.0`): a
`Json::Double` holding it, which is written as `null` in JSON text.

## Building from source

The file is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally you need
Rust 1.70 or newer:

```sh
npm run test:rust   # generate jet.rs and run the conformance suite
```

or, without Node.js:

```sh
python3 generator/generate.py rust && cargo run --manifest-path conformance/rust/Cargo.toml
```
