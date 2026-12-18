//! cargo-fuzz harness for the Rust runtime. Checks the contract every runtime shares
//! (fuzz/README.md), which for Rust means no panics and:
//!   1. validate() returns Ok, whatever the bytes (Err is only for a bad host function).
//!   2. validate() reports no problems exactly when Program::with_functions() succeeds.
//!   3. evaluate_str() returns Ok or Err.
//! cargo-fuzz builds with AddressSanitizer and overflow checks, so those count as bugs too.
#![no_main]

use jet_lang_runtime::{validate, Functions, Program};
use libfuzzer_sys::fuzz_target;
use serde_json::json;
use std::sync::OnceLock;

// The same host functions in every harness, so programs that call them load everywhere.
fn functions() -> &'static Functions {
    static FUNCTIONS: OnceLock<Functions> = OnceLock::new();
    FUNCTIONS.get_or_init(|| {
        Functions::new()
            .add("limit", "double, double, double -> double", |a| {
                let f = |i: usize| a[i].as_f64().unwrap_or(0.0);
                Ok(json!(f(0).max(f(1)).min(f(2))))
            })
            .add("count_keys", "json -> int", |a| {
                Ok(json!(a[0].as_object().map_or_else(|| a[0].as_array().map_or(0, Vec::len), |o| o.len())))
            })
            .add("bad_result", "int -> int", |_| Ok(json!("oops")))
            .add("boom", "int -> int", |_| Err("boom".into()))
    })
}

fuzz_target!(|data: &[u8]| {
    let (text, inputs) = match data.iter().position(|&b| b == 0) {
        Some(nul) => (&data[..nul], &data[nul + 1..]),
        None => (data, &b"{}"[..]),
    };
    let text = String::from_utf8_lossy(text);
    let inputs = String::from_utf8_lossy(inputs);

    let problems = match validate(&text, functions()) {
        Ok(problems) => problems,
        Err(e) => panic!("validate returned Err: {e}"),
    };
    let program = match Program::with_functions(&text, functions()) {
        Ok(program) => program,
        Err(e) => {
            assert!(!problems.is_empty(), "Program failed to load but validate found no problems: {e}");
            return;
        }
    };
    assert!(problems.is_empty(), "validate found problems but Program loaded: {:?}", problems[0]);
    let _ = program.evaluate_str(&inputs);
});
