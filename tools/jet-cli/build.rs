// Generates the Rust runtime (dist/rust/jet.rs) into OUT_DIR, so the CLI always builds against
// the runtime of this checkout. Needs python3.
use std::path::Path;
use std::process::Command;

fn main() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    let out = std::env::var("OUT_DIR").unwrap();
    for dir in ["generator", "spec", "langs/rust", "version.txt"] {
        println!("cargo:rerun-if-changed={}", root.join(dir).display());
    }
    let status = Command::new(std::env::var("PYTHON").unwrap_or_else(|_| "python3".into()))
        .arg(root.join("generator/generate.py"))
        .arg("rust")
        .arg("--out")
        .arg(&out)
        .status()
        .expect("jet-cli needs python3 to generate the runtime (set PYTHON to use another)");
    assert!(status.success(), "generator/generate.py failed");
    let version = std::fs::read_to_string(root.join("version.txt")).unwrap();
    println!("cargo:rustc-env=JET_VERSION={}", version.trim());
    // The runtime as a module of the CLI: main.rs includes this one line.
    let module = Path::new(&out).join("rust/jet.rs");
    std::fs::write(Path::new(&out).join("jet_mod.rs"), format!("#[allow(dead_code, clippy::all)]\n#[path = {:?}]\nmod jet;\n", module)).unwrap();
}
