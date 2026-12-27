use jet_lang_runtime::{Json, Program};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // Load once: parses and type-checks the rule. Takes JSON text, as here, or a Json value.
    let rules = Program::new(&std::fs::read_to_string("shipping.jet.json")?)?;

    // Evaluate as often as you like. JSON text in gives JSON text back, a Json value gives values.
    let basket = r#"[{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]"#;
    let sweden = rules.evaluate_text(&format!(r#"{{"orders": {basket}, "country": "SE"}}"#))?;
    println!("{sweden}");   // {"fee":39,"total":271.0}

    let member = Json::object([("orders", Json::parse(basket)?), ("country", "US".into()), ("is_member", true.into())]);
    println!("{}", rules.evaluate(&member)?);   // {"fee":0,"total":271.0}
    Ok(())
}
