// Cargo.toml: jet-lang-runtime = { version = "...", features = ["bytecode"] }
use jet_lang_runtime::{to_bytecode, to_bytecode_with, BytecodeOptions, Target};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // Compile on the server or in your build; devices load the file with microjet_load_bytecode.
    let rules = std::fs::read_to_string("shipping.jet.json")?;
    let bytes = to_bytecode(&rules)?;
    std::fs::write("shipping.jetb", &bytes)?;
    println!("shipping.jetb: {} bytes", bytes.len());   // shipping.jetb: 372 bytes

    // Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
    let numeric = BytecodeOptions { target: Target::NUMERIC, ..Default::default() };
    if let Err(e) = to_bytecode_with(&rules, &numeric) {
        println!("{}: {}", e.code, e.message);   // unsupported: the target has no strings ...
    }
    Ok(())
}
