//! cargo-fuzz harness for the Rust runtime. Checks the contract every runtime shares
//! (fuzz/README.md), which for Rust means no panics and:
//!   1. validate() returns Ok, whatever the bytes (Err is only for a bad host function).
//!   2. validate() reports no problems exactly when Program::with_functions() succeeds.
//!   3. evaluate_text() returns Ok or Err, and evaluate() the same for the inputs as a value.
//! And the JSON reader and writer agree with serde_json, which only this harness uses.
//! cargo-fuzz builds with AddressSanitizer and overflow checks, so those count as bugs too.
#![no_main]

use jet_lang_runtime::{validate, Functions, Json, Program};
use libfuzzer_sys::fuzz_target;
use serde_json::Value;
use std::sync::OnceLock;

// The same host functions in every harness, so programs that call them load everywhere.
fn functions() -> &'static Functions {
    static FUNCTIONS: OnceLock<Functions> = OnceLock::new();
    FUNCTIONS.get_or_init(|| {
        Functions::new()
            .add("limit", "double, double, double -> double", |a| {
                let f = |i: usize| a[i].as_f64().unwrap_or(0.0);
                Ok(f(0).max(f(1)).min(f(2)).into())
            })
            .add("count_keys", "json -> int", |a| {
                Ok(a[0].as_object().map_or_else(|| a[0].as_array().map_or(0, Vec::len), |o| o.len()).into())
            })
            .add("bad_result", "int -> int", |_| Ok("oops".into()))
            .add("boom", "int -> int", |_| Err("boom".into()))
    })
}

fn to_serde(v: &Json) -> Value {
    match v {
        Json::Null => Value::Null,
        Json::Bool(b) => Value::Bool(*b),
        Json::Int(i) => Value::from(*i),
        Json::Double(d) => Value::from(*d),
        Json::String(s) => Value::String(s.clone()),
        Json::Array(xs) => xs.iter().map(to_serde).collect(),
        Json::Object(o) => o.iter().map(|(k, x)| (k.clone(), to_serde(x))).collect(),
    }
}

/// Equal, with numbers compared by value: serde_json reads -0 as a double, for example.
fn same(a: &Value, b: &Value) -> bool {
    match (a, b) {
        (Value::Number(x), Value::Number(y)) => x.as_f64() == y.as_f64() && (x.as_i64().is_none() || y.as_i64().is_none() || x == y),
        (Value::Array(x), Value::Array(y)) => x.len() == y.len() && x.iter().zip(y).all(|(p, q)| same(p, q)),
        (Value::Object(x), Value::Object(y)) => x.len() == y.len() && x.iter().zip(y).all(|(p, q)| p.0 == q.0 && same(p.1, q.1)),
        _ => a == b,
    }
}

/// Parses text as Json and with serde_json, which must agree, and writes it and reads it back.
fn parse(text: &str) -> Option<Json> {
    let mine = Json::parse(text);
    let theirs = serde_json::from_str::<Value>(text);
    let (mine, theirs) = match (mine, theirs) {
        (Ok(a), Ok(b)) => (a, b),
        (Err(_), Err(_)) => return None,
        (Ok(a), Err(e)) if e.to_string().starts_with("recursion limit") => return Some(a), // its limit is 128
        (Ok(a), Err(e)) => panic!("Json read text that isn't JSON ({e}): {a}"),
        (Err(e), Ok(_)) => panic!("Json rejected valid JSON: {e}"),
    };
    assert!(same(&to_serde(&mine), &theirs), "Json read {mine} instead of {theirs}");
    let out = mine.to_string();
    let again = serde_json::from_str::<Value>(&out).expect("Json writes JSON");
    assert!(same(&again, &theirs), "Json wrote {out} instead of {theirs}");
    let back = Json::parse(&out).expect("Json reads what it wrote");
    assert!(back == mine && back.to_string() == out, "Json didn't read back what it wrote: {out}");
    Some(mine)
}

fuzz_target!(|data: &[u8]| {
    let (text, inputs) = match data.iter().position(|&b| b == 0) {
        Some(nul) => (&data[..nul], &data[nul + 1..]),
        None => (data, &b"{}"[..]),
    };
    let text = String::from_utf8_lossy(text);
    let inputs = String::from_utf8_lossy(inputs);

    parse(&text);
    let problems = match validate(&text, functions()) {
        Ok(problems) => problems,
        Err(e) => panic!("validate returned Err: {e}"),
    };
    let program = match Program::with_functions(&text, functions()) {
        // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
        Ok(program) => program.with_max_work(100_000),
        Err(e) => {
            assert!(!problems.is_empty(), "Program failed to load but validate found no problems: {e}");
            return;
        }
    };
    assert!(problems.is_empty(), "validate found problems but Program loaded: {:?}", problems[0]);
    // Inputs as text and as a value: the same outputs, or the same error.
    let from_text = program.evaluate_text(&inputs);
    match parse(&inputs) {
        Some(value) => assert_eq!(from_text, program.evaluate(&value).map(|out| out.to_string())),
        None => assert!(from_text.is_err(), "evaluate_text took text that isn't JSON: {from_text:?}"),
    }
});
