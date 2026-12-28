// Runs the conformance suite against the generated Rust runtime.
//
//     cargo run --manifest-path conformance/rust/Cargo.toml [-- filter] [--write-bytecode DIR]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
// --threads N [--seconds S] runs the cases from N threads at once: see "Threads" in conformance/README.md.
use jet_lang_runtime::{to_bytecode_with, validate, validate_value, BytecodeOptions, Functions, HostResult, JetError, Json, Problem, Program, Target, VERSION};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::sync::{Arc, Barrier, Mutex};
use std::time::{Duration, Instant};

mod json;

const FETCH_URL: &str = "https://api.example/items";

fn fetch_response() -> Json {
    let text = r#"{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}"#;
    Json::parse(text).unwrap()
}

fn num(v: &Json) -> f64 {
    v.as_f64().unwrap()
}

/// Test host functions; see conformance/README.md.
fn test_function(functions: Functions, name: &str) -> Functions {
    match name {
        "matches" => functions.add("matches", "string, string -> bool", |a| -> HostResult {
            let re = regex::Regex::new(a[1].as_str().unwrap())?;
            Ok(re.is_match(a[0].as_str().unwrap()).into())
        }),
        "limit" => functions.add("limit", "double, double, double -> double", |a| {
            Ok(num(&a[0]).max(num(&a[1])).min(num(&a[2])).into())
        }),
        "total_qty" => functions.add("total_qty", "list<Item> -> int", |a| {
            Ok(a[0].as_array().unwrap().iter().map(|i| i["qty"].as_i64().unwrap()).sum::<i64>().into())
        }),
        "point" => functions.add("point", "int, int -> Point", |a| Ok(Json::object([("x", a[0].clone()), ("y", a[1].clone())]))),
        "bad_result" => functions.add("bad_result", "int -> int", |_| Ok("oops".into())),
        "boom" => functions.add("boom", "int -> int", |_| Err("boom".into())),
        "fetch" => functions.add("fetch", "string -> json", |a| {
            Ok(if a[0].as_str() == Some(FETCH_URL) { fetch_response() } else { Json::object([("error", "not found".into())]) })
        }),
        "count_keys" => functions.add("count_keys", "json -> int", |a| match &a[0] {
            Json::Object(o) => Ok(o.len().into()),
            Json::Array(xs) => Ok(xs.len().into()),
            _ => Err("not a container".into()),
        }),
        other => panic!("unknown test function '{other}'"),
    }
}

/// "work" in a case: evaluating passes with that as its limit, and not with one less.
fn check_work(case: &Json, source: &str, functions: &Functions) -> Option<String> {
    let work = case.get("work")?.as_i64().unwrap() as u64;
    let run = |limit: u64| Program::with_functions(source, functions).unwrap().with_max_work(limit).evaluate(&case["inputs"]);
    if let Err(e) = run(work) {
        return Some(format!("with {work} as its limit: {e}"));
    }
    let less = work.checked_sub(1)?;
    match run(less) {
        Ok(_) => Some(format!("passes with {less} as its limit too")),
        Err(e) if e.message.contains(&format!("more work than its limit of {less}")) => None,
        Err(e) => Some(format!("with {less} as its limit: {e}")),
    }
}

fn show(problems: &[Problem]) -> String {
    let list: Vec<Json> = problems
        .iter()
        .map(|p| {
            Json::object([
                ("code", p.code.clone().into()),
                ("message", p.message.clone().into()),
                ("path", p.path.clone().into()),
                ("line", p.line.into()),
                ("column", p.column.into()),
                ("hint", p.hint.clone().into()),
            ])
        })
        .collect();
    Json::Array(list).to_string()
}

fn check_problems(suite: &Json, problems: &[Problem]) -> Option<String> {
    let shown = show(problems);
    if let Some(want) = suite.get("problems").and_then(Json::as_array) {
        if problems.len() != want.len() {
            return Some(format!("expected {} problems, got {shown}", want.len()));
        }
        for (i, (w, got)) in want.iter().zip(problems).enumerate() {
            let s = |k: &str| w.get(k).and_then(Json::as_str).map(String::from);
            let n = |k: &str| w.get(k).and_then(Json::as_i64).map(|x| x as usize);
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
    if let Some(text) = suite.get("compile_error").and_then(Json::as_str) {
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
fn check_names(program: &Program, rules: &Json) -> Option<String> {
    let inputs: Vec<&str> = rules.get("inputs").and_then(Json::as_object).into_iter().flat_map(|o| o.keys().map(String::as_str)).collect();
    let outputs: Vec<&str> = rules["outputs"].as_array().unwrap().iter().map(|o| o.as_str().unwrap()).collect();
    let got = (program.input_names(), program.output_names());
    if got == (inputs.clone(), outputs.clone()) { None } else { Some(format!("expected the names {inputs:?} and {outputs:?}, got {got:?}")) }
}

fn root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../..")
}

/// Every host function a suite's program calls.
fn suite_functions(suite: &Json) -> Functions {
    let mut functions = Functions::new();
    for f in suite.get("functions").and_then(Json::as_array).into_iter().flatten() {
        functions = test_function(functions, f.as_str().unwrap());
    }
    for (name, f) in suite.get("fixed_functions").and_then(Json::as_object).into_iter().flat_map(|o| o.iter()) {
        let returns = f["returns"].clone();
        functions = functions.add(name, f["sig"].as_str().unwrap(), move |_| Ok(returns.clone()));
    }
    functions
}

/// A suite's program as text. "source" is raw text, for invalid JSON.
fn suite_source(suite: &Json) -> String {
    match suite.get("source").and_then(Json::as_str) {
        Some(raw) => raw.to_string(),
        None => suite["program"].to_string(),
    }
}

/// Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
fn suite_runs(suite: &Json) -> Vec<(&Json, Option<String>)> {
    let cases = suite.get("cases").and_then(Json::as_array).into_iter().flatten();
    cases
        .flat_map(|c| match c.get("inputs_text").and_then(Json::as_str) {
            Some(text) => vec![(c, Some(text.to_string()))],
            None => vec![(c, None), (c, Some(c["inputs"].to_string()))],
        })
        .collect()
}

/// Runs one case; returns what is wrong, if anything.
fn check_case(program: &Program, case: &Json, text: Option<&str>) -> Option<String> {
    let want_error = case.get("error").and_then(Json::as_bool).unwrap_or(false);
    let result = match text {
        Some(text) => program.evaluate_text(text).map(|out| Json::parse(&out).expect("evaluate_text returns JSON")),
        None => program.evaluate(&case["inputs"]).map(Json::Object),
    };
    match result {
        Err(_) if want_error => None,
        Err(e) => Some(format!("JetRuntimeError: {e}")),
        Ok(out) if want_error => Some(format!("expected an error, got {out}")),
        Ok(out) if out != case["outputs"] => Some(format!("expected {}, got {out}", case["outputs"])),
        Ok(_) => None,
    }
}

/// --threads: every thread loads every program and runs every case, on programs that all threads share.
/// A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
fn run_threads(paths: &[PathBuf], threads: usize, seconds: f64) -> bool {
    struct Suite {
        file: String,
        suite: Json,
        functions: Functions,
        source: String,
        program: Mutex<Option<Arc<Program>>>,
    }
    let suites: Vec<Suite> = paths
        .iter()
        .map(|path| {
            let suite = Json::parse(&std::fs::read_to_string(path).unwrap()).unwrap();
            let file = path.file_name().unwrap().to_string_lossy().to_string();
            Suite { file, functions: suite_functions(&suite), source: suite_source(&suite), suite, program: Mutex::new(None) }
        })
        .collect();
    let failures = Mutex::new(Vec::<String>::new());
    let (stop, loads, evaluations) = (AtomicBool::new(false), AtomicUsize::new(0), AtomicUsize::new(0));
    let stopped = || stop.load(Ordering::Relaxed);
    let check = |s: &Suite, why: Option<String>| {
        if let Some(why) = why {
            let mut failures = failures.lock().unwrap();
            failures.push(format!("{}: {why}", s.file));
            if failures.len() >= 20 {
                stop.store(true, Ordering::Relaxed);
            }
        }
    };
    let load = |s: &Suite| {
        let problems = validate(&s.source, &s.functions).unwrap();
        check(s, check_problems(&s.suite, &problems));
        match Program::with_functions(&s.source, &s.functions) {
            Ok(p) => {
                let old = s.program.lock().unwrap().replace(Arc::new(p));
                drop(old);
            }
            Err(e) => check(s, check_error(&e, &problems)),
        }
        match to_bytecode_with(&s.source, &BytecodeOptions { functions: Some(&s.functions), target: Target::FULL }) {
            Err(e) if problems.is_empty() && e.code != "unsupported" => check(s, Some(format!("to_bytecode: {e}"))),
            _ => {}
        }
        loads.fetch_add(1, Ordering::Relaxed);
    };
    let evaluate = |s: &Suite, runs: &[(&Json, Option<String>)]| {
        let program = s.program.lock().unwrap().clone();
        let Some(program) = program else { return };
        for (case, text) in runs {
            check(s, check_case(&program, case, text.as_deref()));
        }
        evaluations.fetch_add(runs.len(), Ordering::Relaxed);
    };
    let start = Barrier::new(threads);
    std::thread::scope(|scope| {
        for i in 0..threads {
            let (suites, start, load, evaluate, stopped) = (&suites, &start, &load, &evaluate, &stopped);
            scope.spawn(move || {
                let runs: Vec<_> = suites.iter().map(|s| suite_runs(&s.suite)).collect();
                start.wait();
                // Together and in the same order, so that the first use of everything happens on many threads.
                for (s, runs) in suites.iter().zip(&runs) {
                    if stopped() {
                        return;
                    }
                    load(s);
                    evaluate(s, runs);
                }
                let end = Instant::now() + Duration::from_secs_f64(seconds);
                let mut n = i;
                while !stopped() && Instant::now() < end {
                    let at = n % suites.len();
                    if n % 50 == 0 {
                        load(&suites[at]);
                    }
                    evaluate(&suites[at], &runs[at]);
                    n += 1;
                }
            });
        }
    });
    let failures = failures.into_inner().unwrap();
    for f in &failures {
        println!("FAIL {f}");
    }
    println!("rust: {threads} threads, {} loads, {} evaluations, {} failed", loads.into_inner(), evaluations.into_inner(), failures.len());
    failures.is_empty()
}

fn main() {
    let (mut filter, mut write_dir, mut target) = (None, None, Target::FULL);
    let (mut threads, mut seconds) = (None, 10.0);
    let mut args = std::env::args().skip(1);
    while let Some(a) = args.next() {
        if a == "--write-bytecode" {
            write_dir = args.next().map(PathBuf::from);
        } else if a == "--threads" {
            threads = args.next().map(|n| n.parse().expect("--threads: a number"));
        } else if a == "--seconds" {
            seconds = args.next().and_then(|n| n.parse().ok()).expect("--seconds: a number");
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
        .filter(|p| !filter.as_ref().is_some_and(|f| !p.file_name().unwrap().to_string_lossy().contains(f.as_str())))
        .collect();
    paths.sort();
    if let Some(threads) = threads {
        // work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
        paths.retain(|p| !p.file_name().unwrap().to_string_lossy().starts_with("work-limit-"));
        std::process::exit(if run_threads(&paths, threads, seconds) { 0 } else { 1 });
    }
    let (mut passed, mut failures) = (0, json::check());

    for path in paths {
        let file = path.file_name().unwrap().to_string_lossy().to_string();
        let suite: Json = Json::parse(&std::fs::read_to_string(&path).unwrap()).unwrap();
        let functions = suite_functions(&suite);
        let source = suite_source(&suite);

        for f in suite.get("bad_functions").and_then(Json::as_array).into_iter().flatten() {
            let (name, sig) = (f["name"].as_str().unwrap(), f["sig"].as_str().unwrap());
            let want = format!("function '{name}': {}", f["error"].as_str().unwrap());
            match Program::with_functions(&source, &Functions::new().add(name, sig, |_| Ok(Json::Null))) {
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
        if suite["program"]["jet"].as_str() != Some(VERSION) {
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
        for (case, text) in suite_runs(&suite) {
            let why = check_case(&program, case, text.as_deref());
            match why.or_else(|| text.is_none().then(|| check_work(case, &source, &functions)).flatten()) {
                None => passed += 1,
                Some(why) => {
                    let how = if text.is_some() { "text" } else { "values" };
                    failures.push(format!("{file} [{}] ({how}): {why}", case["name"].as_str().unwrap()));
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
