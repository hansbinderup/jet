use jet_lang_runtime::{Functions, Program};
use regex::Regex;
use serde_json::{json, Value};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // The app supplies matches(text, regex). Arguments arrive as JSON values.
    let functions = Functions::new().add("matches", "string, string -> bool", |args| {
        let re = Regex::new(args[1].as_str().unwrap_or_default())?;
        Ok(Value::Bool(re.is_match(args[0].as_str().unwrap_or_default())))
    });

    // Signatures are checked when the rule loads, before anything runs.
    let rules = Program::with_functions(&std::fs::read_to_string("signup.jet.json")?, &functions)?;

    let ok = rules.evaluate(&json!({"email": " Ada@Example.com ", "username": "ada_l"}))?;
    println!("{}", serde_json::to_string(&ok)?);    // {"valid":true,"email_ok":true,"username_ok":true}

    let bad = rules.evaluate(&json!({"email": "ada@example", "username": "Ada L"}))?;
    println!("{}", serde_json::to_string(&bad)?);   // {"valid":false,"email_ok":false,"username_ok":false}
    Ok(())
}
