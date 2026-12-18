use jet_lang_runtime::{validate, Functions};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // validate returns every problem instead of stopping at the first, so an editor can mark them all.
    let problems = validate(&std::fs::read_to_string("typo.jet.json")?, &Functions::new())?;

    for p in problems {
        let (line, column, hint) = (p.line.unwrap_or(0), p.column.unwrap_or(0), p.hint.unwrap_or_default());
        println!("{}:{line}:{column} {}: {} ({hint})", p.path, p.code, p.message);
    }
    // steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
    // steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
    Ok(())
}
