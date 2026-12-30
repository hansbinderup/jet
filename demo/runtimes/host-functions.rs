use jet_lang_runtime::{Functions, Program};
use regex::Regex;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // The app supplies matches(text, regex). Arguments arrive as Json values, and it returns one.
    let functions = Functions::builder()
        .add("matches", "string, string -> bool", |args| {
            let re = Regex::new(args[1].as_str().unwrap_or_default())?;
            Ok(re.is_match(args[0].as_str().unwrap_or_default()).into())
        })
        .build()?;

    // Signatures are checked when the rule loads, before anything runs.
    let rules = Program::with_functions(&std::fs::read_to_string("signup.jet.json")?, &functions)?;

    let ok = rules.evaluate_text(r#"{"email": " Ada@Example.com ", "username": "ada_l"}"#)?;
    println!("{ok}");    // {"valid":true,"email_ok":true,"username_ok":true}

    let bad = rules.evaluate_text(r#"{"email": "ada@example", "username": "Ada L"}"#)?;
    println!("{bad}");   // {"valid":false,"email_ok":false,"username_ok":false}
    Ok(())
}
