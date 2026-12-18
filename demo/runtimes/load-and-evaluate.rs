use jet_lang_runtime::Program;
use serde_json::json;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // Load once: parses and type-checks the rule. Takes JSON text or a serde_json::Value.
    let rules = Program::new(&std::fs::read_to_string("shipping.jet.json")?)?;

    // Evaluate as often as you like.
    let basket = json!([{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]);

    let sweden = rules.evaluate(&json!({"orders": basket, "country": "SE"}))?;
    println!("{}", serde_json::to_string(&sweden)?);   // {"fee":39,"total":271.0}

    let member = rules.evaluate(&json!({"orders": basket, "country": "US", "is_member": true}))?;
    println!("{}", serde_json::to_string(&member)?);   // {"fee":0,"total":271.0}
    Ok(())
}
