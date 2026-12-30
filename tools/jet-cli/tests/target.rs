//! `jet-cli build`, `compile`, `validate` and `config-header`, and the target file they read.
mod common;
use common::{Dir, FEE, MATCHES, SIGNUP};

/// The first four bytes of micro-jet bytecode.
fn is_bytecode(d: &Dir, name: &str) -> bool {
    std::fs::read(d.0.join(name)).is_ok_and(|b| b.starts_with(b"JETB"))
}

#[test]
fn compile_writes_bytecode() {
    let d = Dir::new("compile").file("fee.jet.json", FEE).file("signup.jet.json", SIGNUP).file("bad.jet.json", &FEE.replace("total >=", "totl >="));
    d.passes(&["compile", "fee.jet.json"], "fee.jetb: ");
    assert!(is_bytecode(&d, "fee.jetb"));
    d.passes(&["compile", "fee.jet.json", "-o", "out/new/rule.bin"], "source hash");
    assert!(is_bytecode(&d, "out/new/rule.bin"));
    d.fails(&["compile", "signup.jet.json"], "unknown method 'matches'");
    d.passes(&["compile", "signup.jet.json", "-f", MATCHES], "signup.jetb: ");
    d.fails(&["compile", "signup.jet.json", "-f", "matches"], "-f 'matches': expected 'name=signature'");
    d.fails(&["compile", "signup.jet.json", "-f", "size=string -> int"], "function 'size': 'size' is a built-in method and cannot be replaced");
    d.fails(&["compile", "bad.jet.json"], "bad.jet.json: steps.fee, column 17: unknown name 'totl'");
    assert!(!d.0.join("bad.jetb").exists());
    d.fails(&["compile", "gone.jet.json"], "gone.jet.json: cannot read");
}

#[test]
fn build_compiles_the_targets_rules() {
    let d = Dir::new("build")
        .file("rules/fee.jet.json", FEE)
        .file("rules/fee.jet.test.json", "{}")
        .file("rules/notes.json", "{}")
        .file("more/a-fee-1.jet.json", FEE)
        .file("more/b-fee-1.jet.json", FEE)
        .file("signup.jet.json", SIGNUP)
        .file(
            "jet.target.json",
            r#"{ "functions": { "matches": "string, string -> bool" }, "rules": ["rules", "more/a*fee*.json", "signup.jet.json"], "out": "out" }"#,
        );
    let (ok, out, err) = d.jet(&["build"], "");
    assert!(ok && out.lines().count() == 3, "{out}{err}");
    for name in ["fee", "a-fee-1", "signup"] {
        assert!(is_bytecode(&d, &format!("out/{name}.jetb")), "{name}");
    }
    // One bad rule fails the build, but not the other rules.
    let d = d.file("rules/bad.jet.json", &FEE.replace("total >=", "totl >="));
    std::fs::remove_dir_all(d.0.join("out")).unwrap();
    d.fails(&["build"], "1 of 4 rules failed");
    assert!(is_bytecode(&d, "out/signup.jetb") && !d.0.join("out/bad.jetb").exists());
}

#[test]
fn two_rules_cant_become_one_file() {
    let d = Dir::new("same").file("heater/fee.jet.json", FEE).file("cooler/fee.jet.json", FEE).file("other.jet.json", FEE);
    let d = d.file("jet.target.json", r#"{ "rules": ["other.jet.json", "heater", "cooler"], "out": "out" }"#);
    d.fails(&["build"], "fee.jetb; rename one of them");
    assert!(!d.0.join("out").exists(), "nothing is written");
    // Next to each rule there is no clash.
    let d = d.file("jet.target.json", r#"{ "rules": ["heater", "cooler"] }"#);
    d.passes(&["build"], "fee.jetb: ");
    assert!(is_bytecode(&d, "heater/fee.jetb") && is_bytecode(&d, "cooler/fee.jetb"));
    // Listing one rule twice is no clash: it is built once.
    let d = d.file("jet.target.json", r#"{ "rules": ["heater/fee.jet.json", "./heater", "heater/f*.json"], "out": "out" }"#);
    let (ok, out, err) = d.jet(&["build"], "");
    assert!(ok && out.lines().count() == 1, "{out}{err}");
}

#[test]
fn compile_reads_the_target_file() {
    let d = Dir::new("compile-target").file("fee.jet.json", FEE).file("signup.jet.json", SIGNUP);
    let d = d.file("jet.target.json", r#"{ "features": { "doubles": false }, "functions": { "matches": "string, string -> bool" } }"#);
    d.fails(&["compile", "fee.jet.json"], "the target has no doubles (MICROJET_DOUBLES)");
    d.passes(&["compile", "signup.jet.json"], "signup.jetb: ");
    let d = d.file("full.json", "{}");
    d.passes(&["compile", "fee.jet.json", "--target", "full.json"], "fee.jetb: ");
}

#[test]
fn rules_must_fit_the_target() {
    let d = Dir::new("fit").file("fee.jet.json", FEE).file("signup.jet.json", SIGNUP);
    let target = |text: &str| Dir(d.0.clone()).file("jet.target.json", text);
    target(r#"{ "preset": "numeric", "rules": ["fee.jet.json"] }"#).passes(&["validate"], "1 rule, 0 with problems");
    let no_doubles = target(r#"{ "features": { "doubles": false }, "rules": ["fee.jet.json"] }"#);
    no_doubles.fails(&["validate"], "fee.jet.json: unsupported: the target has no doubles (MICROJET_DOUBLES), which this rule needs");
    no_doubles.fails(&["build"], "the target has no doubles");
    target(r#"{ "features": { "host_functions": false }, "functions": { "matches": "string, string -> bool" }, "rules": ["signup.jet.json"] }"#)
        .fails(&["validate"], "the target has no host functions (MICROJET_HOST_FUNCTIONS), which this rule needs for 'matches'");
}

#[test]
fn config_header_prints_the_flags() {
    let d = Dir::new("config").file("jet.target.json", r#"{ "preset": "numeric", "features": { "strings": true, "load_json": false } }"#);
    for line in ["#define MICROJET_PRESET MICROJET_PRESET_NUMERIC\n", "#define MICROJET_STRINGS 1\n", "#define MICROJET_LOAD_JSON 0\n", "#define MICROJET_DATES 0\n"] {
        d.passes(&["config-header"], line);
    }
    for line in ["CONFIG_JET_MICRO_PRESET_NUMERIC=y\n", "CONFIG_JET_MICRO_STRINGS=y\n", "CONFIG_JET_MICRO_LOAD_JSON=n\n"] {
        d.passes(&["config-header", "--kconfig"], line);
    }
}

#[test]
fn target_file_mistakes_are_named() {
    let d = Dir::new("target-mistakes").file("fee.jet.json", FEE);
    d.fails(&["build"], "no jet.target.json here; name a target file with --target");
    for (text, message) in [
        ("[]", "expected an object"),
        ("{", "not valid JSON"),
        (r#"{ "rule": [] }"#, "unknown key 'rule'"),
        (r#"{ "preset": "tiny" }"#, "preset: expected one of full, numeric, minimal"),
        (r#"{ "features": ["doubles"] }"#, "features: expected an object"),
        (r#"{ "features": { "double": true } }"#, "features: unknown feature 'double' (one of doubles, strings,"),
        (r#"{ "features": { "doubles": 1 } }"#, "features.doubles: expected true or false"),
        (r#"{ "features": { "load_json": false, "bytecode": false } }"#, "features: a device needs load_json or bytecode"),
        (r#"{ "functions": { "f": 1 } }"#, "functions.f: expected a signature"),
        (r#"{ "rules": "fee.jet.json" }"#, "rules: expected a list of paths"),
        (r#"{ "out": 1 }"#, "out: expected a path"),
        ("{}", "no rules to build (add \"rules\")"),
        (r#"{ "rules": ["*.jet"] }"#, "rules: nothing matches '*.jet'"),
    ] {
        Dir(d.0.clone()).file("device.json", text).fails(&["build", "--target", "device.json"], &format!("device.json: {message}"));
    }
}

/// The examples, the CLI's page and the sandbox point at the address each schema is published at.
#[test]
fn schemas_are_used_by_their_address() {
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    let read = |file: &str| std::fs::read_to_string(root.join(file)).unwrap();
    for (schema, users) in [
        ("target.schema.json", ["examples/jet.target.json", "docs/tools/jet-cli.md", "demo/app/micro.js"].as_slice()),
        ("test.schema.json", &["examples/shipping.jet.test.json", "docs/tools/jet-cli.md"]),
    ] {
        let address = format!("https://hansbinderup.github.io/jet/schema/v1/{schema}");
        assert!(read(&format!("tools/jet-cli/{schema}")).contains(&format!("\"$id\": \"{address}\"")), "{schema}");
        for user in users {
            assert!(read(user).contains(&address), "{user}: {address}");
        }
    }
}
