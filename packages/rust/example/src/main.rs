// A tiny app that uses the built crate, run by CI to check it packages and works.
use jet_lang_runtime::{validate, Functions, Program, VERSION};
use serde_json::{json, Value};

fn main() {
    let rules = Program::new(&format!(
        r#"{{
          "jet": "{VERSION}",
          "inputs": {{ "total": "double", "is_member": "bool = false" }},
          "steps": {{ "fee": "if is_member || total >= 500 then 0 else 39" }},
          "outputs": ["fee"]
        }}"#
    ))
    .expect("the rules load");
    let output = rules.evaluate(&json!({ "total": 120 })).expect("the rules evaluate");
    assert_eq!(output["fee"].as_f64(), Some(39.0), "unexpected {output:?}");

    let problems = validate(&format!(r#"{{"jet": "{VERSION}", "steps": {{"a": "b + 1"}}, "outputs": ["a"]}}"#), &Functions::new())
        .expect("no host functions to get wrong");
    assert_eq!(problems.first().map(|p| p.code.as_str()), Some("unknown_name"));

    assert!(Program::new("{").is_err(), "expected a JetError");

    println!("jet-lang-runtime crate OK {}", Value::Object(output));
}
