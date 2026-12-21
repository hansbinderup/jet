# Jet for Rust

A single source file, `jet.rs`, packaged as the crate `jet-lang-runtime`. Its
only dependency is [serde_json](https://crates.io/crates/serde_json): inputs
and outputs are `serde_json::Value`s. Rust 1.70+, no `unsafe`.

## Install

```sh
cargo add jet-lang-runtime serde_json
```

```rust
use jet_lang_runtime::{Program, JetError, JetRuntimeError};
use serde_json::json;
```

Without crates.io, download
[`jet.rs`](https://github.com/hansbinderup/jet/releases/latest/download/jet.rs)
from the latest release, add it to your crate as a module (`mod jet;`), and
depend on `serde_json` with the `preserve_order` feature.

The crate turns on serde_json's `preserve_order` feature, so objects keep the
order they were written in: outputs come back in the order the program lists
them, and records in the order of their fields. Cargo enables a feature for
every user of a crate, so the rest of your app gets ordered `serde_json` maps
too.

## Load and evaluate

```rust
// Load once: parses and type-checks the rules. Takes JSON text (or a Value, see below).
let rules = Program::new(&std::fs::read_to_string("shipping.jet.json")?)?;

// Evaluate as often as you like. Inputs are a JSON object; so are the outputs.
let out = rules.evaluate(&json!({ "orders": [], "country": "DK" }))?;
println!("{}", serde_json::to_string(&out)?);   // {"fee":39,"total":0.0}
let fee = out["fee"].as_f64();
```

> [!WARNING]
> `Program::new` returns `Err(JetError)` if the rule is broken, and `evaluate` returns
> `Err(JetRuntimeError)` if the inputs are bad. The `?` above passes them up;
> [Errors](#errors) shows what to do with each.

`Program::from_value(&value, &functions)` loads a program that is already a
`serde_json::Value`, and `evaluate_str` takes the inputs as JSON text.
`rules.input_names()` and `rules.output_names()` list what the program expects
and returns.

A `Program` never changes after loading and is `Send + Sync`, so one instance
(in an `Arc`, or a `static`) can evaluate on many threads at once.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page pass the errors up with `?` to stay short; in your app, decide what each one means.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `Program::new` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. |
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

Problems in the rules never make `validate` fail; only a badly registered host
function does (a bug in the app). A `JetError` from loading carries the same
fields (`code`, `path`, `line`, `column`, `hint`) plus `problems`, the full
list. The codes are listed in [SPEC.md](../../SPEC.md#validation).

## Your own functions

Pass `Functions` when loading. Each function has a name, a signature and a
closure that takes the arguments as a slice of JSON values and returns a JSON
value of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```rust
use jet_lang_runtime::{Functions, Program};
use regex::Regex;
use serde_json::Value;

let functions = Functions::new()
    .add("matches", "string, string -> bool", |a| {
        let re = Regex::new(a[1].as_str().unwrap_or_default())?;
        Ok(Value::Bool(re.is_match(a[0].as_str().unwrap_or_default())))
    })
    .add("lookup", "string -> json", move |a| Ok(cache.get(a[0].as_str().unwrap_or_default())));

let rules = Program::with_functions(&rules_json, &functions)?;
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs: that is a load error. A function that
fails during `evaluate` causes a runtime error. [Errors](#errors) covers both. A function can't replace a built-in.
An error returned by a function becomes a `JetRuntimeError` ("matches()
failed: ..."); return a `JetRuntimeError` yourself to choose the exact
message. Closures must be `Send + Sync`, since the program they belong to is.
Functions are synchronous: fetch remote data before calling `evaluate` and
hand it to the rules as a `json` input.

## Compiling rules for micro-jet

With the crate's `bytecode` feature, `to_bytecode` compiles a program to
[micro-jet](micro.md#bytecode) bytecode, so a server in Rust can send devices
rules they load without parsing or type checking (format in
[SPEC.md](../../SPEC.md#10-bytecode-optional)):

```sh
cargo add jet-lang-runtime --features bytecode
```

```rust
use jet_lang_runtime::to_bytecode;

let bytes = to_bytecode(&source)?; // load on the device with microjet_load_bytecode
```

`to_bytecode_with` takes options, each of them optional: host functions, as
the devices register them with the same signatures (they are never called),
and the device's micro-jet build.

```rust
use jet_lang_runtime::{to_bytecode_with, BytecodeOptions, Target};

let bytes = to_bytecode_with(&source, &BytecodeOptions {
    functions: Some(&functions),
    target: Target::NUMERIC,
})?;
let bytes = to_bytecode_with(&source, &BytecodeOptions { target: Target::MINIMAL, ..Default::default() })?;
```

It fails like loading for a program with problems, and with the code
`unsupported` for one micro-jet can't run, such as one with a `json` value.
The target is a preset (`Target::FULL`, the default, `Target::NUMERIC` or
`Target::MINIMAL`) or a `Target` with each feature set, and a rule that needs
a feature the device leaves out fails with `unsupported`, naming it.
Compile for the micro-jet release your devices run: they refuse bytecode from
another release.

## Types at the boundary

| Jet | JSON in | Rust out |
|---|---|---|
| `bool` | `true` / `false` | `Value::Bool` |
| `int` | a whole number (64-bit), such as `3` or `3.0` | a number; read it with `as_i64()` |
| `double` | any number | a number; read it with `as_f64()` |
| `string` | a string | `Value::String` |
| `list<T>` | an array | `Value::Array` |
| record | an object with the declared fields | `Value::Object` |
| `json` | any JSON value, `null` included | as is |

Inputs with a default (`"bool = false"`) may be left out. Strings count Unicode
code points, as in every Jet runtime, so `'😀'.length()` is 1 although it is 4
bytes in UTF-8. Integer overflow beyond 64 bits is an error. JSON has no NaN or
infinity, so a `double` output that is NaN or infinite (`0.0 / 0.0`) comes back
as `null`.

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
