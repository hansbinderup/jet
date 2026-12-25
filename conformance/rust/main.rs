// Runs the conformance suite against the generated Rust runtime.
//
//     cargo run --manifest-path conformance/rust/Cargo.toml [-- filter] [--write-bytecode DIR]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
use jet_lang_runtime::{to_bytecode_with, validate, validate_value, BytecodeOptions, Target, Functions, HostResult, JetError, Problem, Program, VERSION};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};

const FETCH_URL: &str = "https://api.example/items";

fn fetch_response() -> Value {
    json!({"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}})
}

fn num(v: &Value) -> f64 {
    v.as_f64().unwrap()
}

/// Test host functions; see conformance/README.md.
fn test_function(functions: Functions, name: &str) -> Functions {
    match name {
        "matches" => functions.add("matches", "string, string -> bool", |a| -> HostResult {
            let re = regex::Regex::new(a[1].as_str().unwrap())?;
            Ok(Value::Bool(re.is_match(a[0].as_str().unwrap())))
        }),
        "limit" => functions.add("limit", "double, double, double -> double", |a| {
            Ok(json!(num(&a[0]).max(num(&a[1])).min(num(&a[2]))))
        }),
        "total_qty" => functions.add("total_qty", "list<Item> -> int", |a| {
            Ok(json!(a[0].as_array().unwrap().iter().map(|i| i["qty"].as_i64().unwrap()).sum::<i64>()))
        }),
        "point" => functions.add("point", "int, int -> Point", |a| Ok(json!({"x": a[0], "y": a[1]}))),
        "bad_result" => functions.add("bad_result", "int -> int", |_| Ok(json!("oops"))),
        "boom" => functions.add("boom", "int -> int", |_| Err("boom".into())),
        "fetch" => functions.add("fetch", "string -> json", |a| {
            Ok(if a[0] == FETCH_URL { fetch_response() } else { json!({"error": "not found"}) })
        }),
        "count_keys" => functions.add("count_keys", "json -> int", |a| match &a[0] {
            Value::Object(o) => Ok(json!(o.len())),
            Value::Array(xs) => Ok(json!(xs.len())),
            _ => Err("not a container".into()),
        }),
        other => panic!("unknown test function '{other}'"),
    }
}

/// Deep equality where numbers compare by value (3 == 3.0).
fn same(a: &Value, b: &Value) -> bool {
    match (a, b) {
        (Value::Number(x), Value::Number(y)) => x.as_f64() == y.as_f64(),
        (Value::Array(x), Value::Array(y)) => x.len() == y.len() && x.iter().zip(y).all(|(p, q)| same(p, q)),
        (Value::Object(x), Value::Object(y)) => {
            x.len() == y.len() && x.iter().all(|(k, v)| y.get(k).is_some_and(|w| same(v, w)))
        }
        _ => a == b,
    }
}

fn show(problems: &[Problem]) -> String {
    let list: Vec<Value> = problems
        .iter()
        .map(|p| json!({"code": p.code, "message": p.message, "path": p.path, "line": p.line, "column": p.column, "hint": p.hint}))
        .collect();
    Value::Array(list).to_string()
}

fn check_problems(suite: &Value, problems: &[Problem]) -> Option<String> {
    let shown = show(problems);
    if let Some(want) = suite.get("problems").and_then(Value::as_array) {
        if problems.len() != want.len() {
            return Some(format!("expected {} problems, got {shown}", want.len()));
        }
        for (i, (w, got)) in want.iter().zip(problems).enumerate() {
            let s = |k: &str| w.get(k).and_then(Value::as_str).map(String::from);
            let n = |k: &str| w.get(k).and_then(Value::as_u64).map(|x| x as usize);
            if s("code").as_deref() != Some(got.code.as_str()) {
                return Some(format!("problem {i}: expected code {:?}, got {shown}", s("code")));
            }
            if s("path").as_deref() != Some(got.path.as_str()) {
                return Some(format!("problem {i}: expected path {:?}, got {shown}", s("path")));
            }
            if n("line") != got.line {
                return Some(format!("problem {i}: expected line {:?}, got {shown}", n("line")));
            }
            if n("column") != got.column {
                return Some(format!("problem {i}: expected column {:?}, got {shown}", n("column")));
            }
            if s("hint") != got.hint {
                return Some(format!("problem {i}: expected hint {:?}, got {shown}", s("hint")));
            }
            if let Some(m) = s("message") {
                if !got.message.contains(&m) {
                    return Some(format!("problem {i}: expected message containing '{m}', got {shown}"));
                }
            }
        }
        return None;
    }
    if let Some(text) = suite.get("compile_error").and_then(Value::as_str) {
        let hit = problems.iter().any(|p| format!("{}: {}", p.path, p.message).contains(text) || p.message.contains(text));
        return if hit { None } else { Some(format!("expected a problem containing '{text}', got {shown}")) };
    }
    if problems.is_empty() { None } else { Some(format!("expected no problems, got {shown}")) }
}

/// A JetError must carry the same problems as validate(), and be the first of them.
fn check_error(e: &JetError, problems: &[Problem]) -> Option<String> {
    let Some(want) = problems.first() else { return Some(format!("JetError: {e}")) };
    let first = (&e.code, e.path.as_ref(), e.line, e.column, &e.hint) == (&want.code, Some(&want.path), want.line, want.column, &want.hint);
    if !first || !e.message.ends_with(&want.message) {
        return Some(format!("expected the first problem, {want:?}, got {e:?}"));
    }
    if e.problems == problems { None } else { Some(format!("expected the problems {}, got {}", show(problems), show(&e.problems))) }
}

/// The names a program gives must be the ones it declares, in order.
fn check_names(program: &Program, rules: &Value) -> Option<String> {
    let inputs: Vec<&str> = rules.get("inputs").and_then(Value::as_object).into_iter().flat_map(|o| o.keys().map(String::as_str)).collect();
    let outputs: Vec<&str> = rules["outputs"].as_array().unwrap().iter().map(|o| o.as_str().unwrap()).collect();
    let got = (program.input_names(), program.output_names());
    if got == (inputs.clone(), outputs.clone()) { None } else { Some(format!("expected the names {inputs:?} and {outputs:?}, got {got:?}")) }
}

fn root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../..")
}

fn main() {
    let (mut filter, mut write_dir, mut target) = (None, None, Target::FULL);
    let mut args = std::env::args().skip(1);
    while let Some(a) = args.next() {
        if a == "--write-bytecode" {
            write_dir = args.next().map(PathBuf::from);
        } else if a == "--target" {
            target = match args.next().as_deref() {
                Some("full") => Target::FULL,
                Some("numeric") => Target::NUMERIC,
                Some("minimal") => Target::MINIMAL,
                other => panic!("--target: expected full, numeric or minimal, got {other:?}"),
            };
        } else {
            filter = Some(a);
        }
    }
    if let Some(d) = &write_dir {
        std::fs::create_dir_all(d).unwrap();
    }
    let mut compiled = 0;
    let mut not_compiled = Vec::<String>::new();
    let mut paths: Vec<PathBuf> = std::fs::read_dir(root().join("conformance/cases"))
        .unwrap()
        .map(|e| e.unwrap().path())
        .filter(|p| p.extension().is_some_and(|x| x == "json"))
        .collect();
    paths.sort();
    let (mut passed, mut failures) = (0, Vec::<String>::new());

    for path in paths {
        let file = path.file_name().unwrap().to_string_lossy().to_string();
        if filter.as_ref().is_some_and(|f| !file.contains(f.as_str())) {
            continue;
        }
        let suite: Value = serde_json::from_str(&std::fs::read_to_string(&path).unwrap()).unwrap();
        let mut functions = Functions::new();
        for f in suite.get("functions").and_then(Value::as_array).into_iter().flatten() {
            functions = test_function(functions, f.as_str().unwrap());
        }
        for (name, f) in suite.get("fixed_functions").and_then(Value::as_object).into_iter().flatten() {
            let returns = f["returns"].clone();
            functions = functions.add(name, f["sig"].as_str().unwrap(), move |_| Ok(returns.clone()));
        }
        // "source": raw text, for invalid JSON
        let source = match suite.get("source").and_then(Value::as_str) {
            Some(raw) => raw.to_string(),
            None => suite["program"].to_string(),
        };

        for f in suite.get("bad_functions").and_then(Value::as_array).into_iter().flatten() {
            let (name, sig) = (f["name"].as_str().unwrap(), f["sig"].as_str().unwrap());
            let want = format!("function '{name}': {}", f["error"].as_str().unwrap());
            match Program::with_functions(&source, &Functions::new().add(name, sig, |_| Ok(Value::Null))) {
                Err(e) if e.code == "invalid_function" && e.message.contains(&want) => passed += 1,
                Err(e) => failures.push(format!("{file}: expected invalid_function, {want}, got {}, {}", e.code, e.message)),
                Ok(_) => failures.push(format!("{file}: {want}: loaded")),
            }
        }

        // validate() must agree with loading: no problems for a good program, the listed ones otherwise.
        let problems = match validate(&source, &functions) {
            Ok(problems) => {
                if let Some(p) = check_problems(&suite, &problems) {
                    failures.push(format!("{file}: validate: {p}"));
                    continue;
                }
                problems
            }
            Err(e) => {
                failures.push(format!("{file}: validate: {e}"));
                continue;
            }
        };
        if let Some(parsed) = suite.get("program") {
            if validate_value(parsed, &functions).as_ref() != Ok(&problems) {
                failures.push(format!("{file}: validate_value differs from validate"));
            }
        }

        // Load from text and, unless the case is about the text, from the parsed program.
        let loaded = Program::with_functions(&source, &functions).and_then(|p| match suite.get("program") {
            Some(parsed) => Program::from_value(parsed, &functions),
            None => Ok(p),
        });
        let program = match loaded {
            Ok(p) => p,
            Err(e) => {
                match check_error(&e, &problems) {
                    None => passed += 1,
                    Some(why) => failures.push(format!("{file}: load: {why}")),
                }
                continue;
            }
        };
        if let Some(p) = problems.first() {
            failures.push(format!("{file}: expected a load error, {}", p.message));
            continue;
        }
        if let Some(why) = check_names(&program, &suite["program"]) {
            failures.push(format!("{file}: {why}"));
        }
        if suite["program"]["jet"] != VERSION {
            failures.push(format!("{file}: VERSION is {VERSION}"));
        }
        if let Some(d) = &write_dir {
            match to_bytecode_with(&source, &BytecodeOptions { functions: Some(&functions), target }) {
                Ok(bytes) => {
                    std::fs::write(d.join(path.with_extension("jetb").file_name().unwrap()), bytes).unwrap();
                    compiled += 1;
                }
                Err(e) if e.code == "unsupported" => not_compiled.push(format!("{file}: {}", e.message)),
                Err(e) => failures.push(format!("{file}: to_bytecode: {}: {}", e.code, e.message)),
            }
        }
        // Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
        let runs = suite["cases"].as_array().unwrap().iter().flat_map(|c| match c.get("inputs_text").and_then(Value::as_str) {
            Some(text) => vec![(c, Some(text.to_string()))],
            None => vec![(c, None), (c, Some(c["inputs"].to_string()))],
        });
        for (case, text) in runs {
            let at = format!("{file} [{}] ({})", case["name"].as_str().unwrap(), if text.is_some() { "text" } else { "values" });
            let want_error = case.get("error").and_then(Value::as_bool).unwrap_or(false);
            let result = match &text {
                Some(text) => program.evaluate_str(text),
                None => program.evaluate(&case["inputs"]),
            };
            match result {
                Err(e) => {
                    if want_error {
                        passed += 1;
                    } else {
                        failures.push(format!("{at}: JetRuntimeError: {e}"));
                    }
                }
                Ok(out) => {
                    let out = Value::Object(out);
                    if want_error {
                        failures.push(format!("{at}: expected an error, got {out}"));
                    } else if !same(&out, &case["outputs"]) {
                        failures.push(format!("{at}: expected {}, got {out}", case["outputs"]));
                    } else {
                        passed += 1;
                    }
                }
            }
        }
    }

    for f in &failures {
        println!("FAIL {f}");
    }
    if write_dir.is_some() {
        for n in &not_compiled {
            println!("not compiled {n}");
        }
        println!("rust: {compiled} programs compiled to bytecode, {} not supported by micro-jet", not_compiled.len());
    }
    println!("rust: {passed} passed, {} failed", failures.len());
    std::process::exit(if failures.is_empty() { 0 } else { 1 });
}
