use jet_lang_runtime::Program;
use serde_json::json;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // A broken rule fails when it loads, so it can be rejected on upload.
    if let Err(e) = Program::new(&std::fs::read_to_string("typo.jet.json")?) {
        println!("rejected: {e}");   // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A valid rule can still fail on bad input while it runs.
    let split = Program::new(&std::fs::read_to_string("split.jet.json")?)?;
    println!("{}", serde_json::to_string(&split.evaluate(&json!({"bill": 100, "people": 4}))?)?);   // {"share":25}
    if let Err(e) = split.evaluate(&json!({"bill": 100, "people": 0})) {
        println!("failed: {e}");     // failed: division by zero
    }
    Ok(())
}
