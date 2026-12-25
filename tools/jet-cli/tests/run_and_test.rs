//! `jet-cli run` and `jet-cli test`, through the program itself.
mod common;
use common::{Dir, FEE, MATCHES, SIGNUP};

/// A test file with one test.
fn one(test: &str) -> String {
    format!(r#"{{ "tests": [{{ "name": "t", {test} }}] }}"#)
}

#[test]
fn run_prints_the_outputs() {
    let d = Dir::new("run").file("fee.jet.json", FEE).file("in.json", r#"{ "total": 100 }"#);
    let want = "{\n  \"fee\": 39,\n  \"vat\": 20.0\n}\n";
    assert_eq!(d.jet(&["run", "fee.jet.json", "in.json"], ""), (true, want.into(), "".into()));
    assert_eq!(d.jet(&["run", "fee.jet.json", "-"], r#"{ "total": 100 }"#), (true, want.into(), "".into()));
}

#[test]
fn run_reports_errors_on_stderr() {
    let d = Dir::new("run-errors").file("fee.jet.json", FEE).file("bad.jet.json", &FEE.replace("total >=", "totl >="));
    let (ok, out, err) = d.jet(&["run", "fee.jet.json"], "");
    assert_eq!((ok, out.as_str(), err.as_str()), (false, "", "fee.jet.json: missing input 'total'\n"));
    let (ok, out, err) = d.jet(&["run", "bad.jet.json"], "");
    assert_eq!((ok, out.as_str()), (false, ""));
    assert!(err.contains("bad.jet.json: steps.fee 1:17: unknown_name"), "{err}");
    let (ok, _, err) = d.jet(&["run", "fee.jet.json", "-"], r#"{ "total": 1, "is_membr": true }"#);
    assert!(ok && err.contains("ignoring 'is_membr'"), "{err}");
}

#[test]
fn run_answers_host_functions() {
    let d = Dir::new("run-functions")
        .file("signup.jet.json", SIGNUP)
        .file("in.json", r#"{ "email": "a@b.dk" }"#)
        .file("answers.json", r#"{ "matches": [{ "args": ["a@b.dk", "@"], "returns": true }] }"#)
        .file("fails.json", r#"{ "matches": [{ "error": "bad pattern" }] }"#);
    let run = ["run", "signup.jet.json", "in.json", "-f", MATCHES];
    d.passes(&[&run[..], &["-a", "answers.json"]].concat(), "\"ok\": true");
    d.fails(&[&run[..], &["-a", "fails.json"]].concat(), "bad pattern");
    d.fails(&run, "no answer for the call matches(\"a@b.dk\", \"@\"); give one with --answers");
    d.fails(&["run", "signup.jet.json", "in.json", "-a", "answers.json"], "matches: no signature for this function");
}

#[test]
fn test_compares_outputs() {
    let d = Dir::new("test-outputs").file("fee.jet.json", FEE);
    let check = |test: &str| Dir(d.0.clone()).file("fee.jet.test.json", &one(test));
    // Outputs left out aren't compared, and a fraction may be off by rounding.
    check(r#""inputs": { "total": 100 }, "outputs": { "fee": 39.0 }"#).passes(&["test"], "1 test, 0 failed");
    check(r#""inputs": { "total": 0.7 }, "outputs": { "vat": 0.14 }"#).passes(&["test"], "1 test passed");
    check(r#""inputs": { "total": 100 }, "outputs": { "fee": 40 }"#).fails(&["test"], "fee.jet.test.json: t: fee: expected 40, got 39");
    check(r#""inputs": { "total": 0.7 }, "outputs": { "vat": 0.1401 }"#).fails(&["test"], "vat: expected 0.1401");
    check(r#""inputs": { "total": 1 }, "outputs": { "tax": 1 }"#).fails(&["test"], "the rule has no output 'tax'");
    check(r#""inputs": { "total": 1, "is_membr": true }, "outputs": { "fee": 39 }"#).fails(&["test"], "the rule has no input 'is_membr'");
}

#[test]
fn test_expects_errors() {
    let d = Dir::new("test-errors").file("fee.jet.json", FEE);
    let check = |test: &str| Dir(d.0.clone()).file("fee.jet.test.json", &one(test));
    check(r#""error": true"#).passes(&["test"], "0 failed");
    check(r#""error": "missing input 'total'""#).passes(&["test"], "0 failed");
    check(r#""error": "division""#).fails(&["test"], "expected an error with 'division', got 'missing input 'total''");
    check(r#""inputs": { "total": 1 }, "error": true"#).fails(&["test"], "expected an error, but it evaluates");
}

#[test]
fn test_answers_host_functions() {
    let d = Dir::new("test-functions").file("signup.jet.json", SIGNUP).file("jet.target.json", r#"{ "functions": { "matches": "string, string -> bool" } }"#);
    let check = |text: &str| Dir(d.0.clone()).file("signup.jet.test.json", text);
    // The test's own answers go before the file's.
    check(
        r#"{ "functions": { "matches": [{ "args": ["a@b", "@"], "returns": true }, { "returns": false }] }, "tests": [
          { "name": "a", "inputs": { "email": "a@b" }, "outputs": { "ok": true } },
          { "name": "b", "inputs": { "email": "ab" }, "outputs": { "ok": false } },
          { "name": "c", "inputs": { "email": "ab" }, "functions": { "matches": [{ "returns": true }] }, "outputs": { "ok": true } },
          { "name": "d", "inputs": { "email": "ab" }, "functions": { "matches": [{ "error": "offline" }] }, "error": "offline" } ] }"#,
    )
    .passes(&["test"], "4 tests, 0 failed");
    // A call without an answer is never the error a test expects.
    check(&one(r#""inputs": { "email": "ab" }, "error": true"#)).fails(&["test"], "no answer for the call matches(\"ab\", \"@\"); add one to \"functions\"");
}

#[test]
fn test_finds_the_tests() {
    let passing = one(r#""inputs": { "total": 1 }, "outputs": { "fee": 39 }"#);
    let d = Dir::new("test-files")
        .file("rules/fee.jet.json", FEE)
        .file("rules/other.jet.json", FEE)
        .file("rules/fee.jet.test.json", &passing)
        .file("jet.target.json", r#"{ "rules": ["rules/*.json"] }"#);
    d.passes(&["test"], "other.jet.json: no tests\n1 test, 0 failed");
    d.passes(&["validate"], "2 rules, 0 with problems");
    d.passes(&["test", "rules"], "1 test, 0 failed");
    d.passes(&["test", "rules/fee.jet.test.json"], "1 test, 0 failed");
    d.fails(&["test", "nothing.json"], "nothing.json: cannot read");
    d.fails(&["test", "."], "no *.jet.test.json here");
    // A test file elsewhere names its rule.
    let d = d.file("tests/fees.json", &passing.replacen('{', r#"{ "rule": "../rules/fee.jet.json","#, 1));
    d.passes(&["test", "tests/fees.json"], "1 test, 0 failed");
    // The rule is gone, or broken: its tests fail rather than disappear.
    let d = d.file("rules/gone.jet.test.json", &passing);
    d.fails(&["test"], "gone.jet.json: cannot read");
    let d = d.file("rules/gone.jet.json", &FEE.replace("total >=", "totl >="));
    d.fails(&["test"], "2 tests, 1 failed");
    let d = d.file("rules/gone.jet.test.json", r#"{ "tests": [{ "name": "t", "output": {} }] }"#);
    d.fails(&["test"], "tests[0]: unknown key 'output'");
    Dir::new("test-none").fails(&["test"], "no tests: no *.jet.test.json");
}
