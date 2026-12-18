# jet-lang-runtime

The Rust runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. One
source file, no dependencies beyond serde_json. Rust 1.70+.

```sh
cargo add jet-lang-runtime
```

```rust
use jet_lang_runtime::Program;
use serde_json::json;

let rules = Program::new(r#"{
  "jet": "0.1",
  "inputs": { "total": "double", "is_member": "bool = false" },
  "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
  "outputs": ["fee"]
}"#)?;

let outputs = rules.evaluate(&json!({ "total": 120 }))?;
println!("{}", serde_json::Value::Object(outputs));  // {"fee":39}
```

- [Rust guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/rust.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/)

This crate is generated from the Jet repository; report issues and send
changes there.
