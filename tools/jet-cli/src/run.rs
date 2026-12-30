//! `jet-cli run` and `jet-cli test`: evaluate rules here, with the Rust runtime.
//!
//! The app's host functions don't exist here, so a file answers their calls: a list of
//! `{ "args": [...], "returns": value }` per function, where the first entry whose args match
//! answers. Their signatures come from the target file or -f, as for the other commands.
use crate::jet::{Json, Object};
use crate::{count, jet, print_problems, read_json, wildcard, TargetFile};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};

const TEST_FILES: &str = "*.jet.test.json";

// ------------------------------------------------------------------ host functions

/// One entry of a function's answers.
#[derive(Clone)]
struct Answer {
    /// The arguments it answers; None answers any call.
    args: Option<Vec<Json>>,
    result: Result<Json, String>,
}

type Answers = BTreeMap<String, Vec<Answer>>;

fn read_answers(v: &Json, t: &TargetFile) -> Result<Answers, String> {
    let functions = v.as_object().ok_or("expected an object of function name: answers")?;
    let mut out = Answers::new();
    for (name, list) in functions.iter() {
        if !t.functions.iter().any(|f| &f.0 == name) {
            return Err(format!("{name}: no signature for this function; add it to \"functions\" in the target file, or pass -f '{name}=...'"));
        }
        let list = list.as_array().ok_or_else(|| format!("{name}: expected a list of answers such as {{ \"args\": [1], \"returns\": 2 }}"))?;
        let answers = list.iter().enumerate().map(|(i, a)| read_answer(a).map_err(|e| format!("{name}[{i}]: {e}")));
        out.insert(name.clone(), answers.collect::<Result<_, _>>()?);
    }
    Ok(out)
}

fn read_answer(v: &Json) -> Result<Answer, String> {
    let a = v.as_object().ok_or("expected an object such as { \"args\": [1], \"returns\": 2 }")?;
    known_keys(a, &["args", "returns", "error"])?;
    let args = match a.get("args") {
        Some(args) => Some(args.as_array().ok_or("args: expected a list")?.clone()),
        None => None,
    };
    let result = match (a.get("returns"), a.get("error")) {
        (Some(v), None) => Ok(v.clone()),
        (None, Some(Json::String(e))) => Err(e.clone()),
        (None, Some(_)) => return Err("error: expected the message the function fails with".into()),
        _ => return Err("expected either \"returns\" or \"error\"".into()),
    };
    Ok(Answer { args, result })
}

/// The first call that nothing answered, if any.
type Unanswered = Arc<Mutex<Option<String>>>;

/// The target's functions, answered from `answers`, the first map that has an answer first. A
/// call nothing answers fails the evaluation and is noted in the second value, so a test that
/// expects an error can tell it from the rule's own errors.
fn answered(t: &TargetFile, answers: &[&Answers]) -> Result<(jet::Functions, Unanswered), String> {
    let unanswered = Arc::new(Mutex::new(None));
    let mut fs = jet::Functions::builder();
    for (name, signature) in &t.functions {
        let mine: Vec<Answer> = answers.iter().filter_map(|a| a.get(name)).flatten().cloned().collect();
        let (name_, unanswered) = (name.clone(), unanswered.clone());
        fs = fs.add(name, signature, move |args| {
            let found = mine.iter().find(|a| match &a.args {
                Some(want) => want.len() == args.len() && want.iter().zip(args).all(|(w, g)| same(w, g)),
                None => true,
            });
            match found {
                Some(a) => a.result.clone().map_err(Into::into),
                None => {
                    let args: Vec<String> = args.iter().map(Json::to_string).collect();
                    let message = format!("no answer for the call {name_}({})", args.join(", "));
                    unanswered.lock().unwrap().get_or_insert(message.clone());
                    Err(jet::JetRuntimeError::new(message).into())
                }
            }
        });
    }
    Ok((fs.build().map_err(|e| e.to_string())?, unanswered))
}

// ------------------------------------------------------------------ run

pub fn run(rule: &Path, inputs: Option<&Path>, answers: Option<&Path>, t: &TargetFile) -> Result<(), String> {
    let source = std::fs::read_to_string(rule).map_err(|e| format!("{}: cannot read: {e}", rule.display()))?;
    let answers = match answers {
        Some(p) => read_answers(&read_json(p)?, t).map_err(|e| format!("{}: {e}", p.display()))?,
        None => Answers::new(),
    };
    let inputs = match inputs {
        Some(p) if p == Path::new("-") => {
            let text = std::io::read_to_string(std::io::stdin()).map_err(|e| format!("stdin: cannot read: {e}"))?;
            Json::parse(&text).map_err(|e| format!("stdin: not valid JSON: {e}"))?
        }
        Some(p) => read_json(p)?,
        None => Json::Object(Object::new()),
    };
    let (functions, unanswered) = answered(t, &[&answers])?;
    let Some(program) = load(rule, &source, &functions)? else { return Err(String::new()) };
    if let Some(name) = unknown_input(&program, &inputs) {
        eprintln!("{}: ignoring '{name}': the rule has no such input", rule.display());
    }
    let result = program.evaluate(&inputs);
    if let Some(call) = unanswered.lock().unwrap().take() {
        return Err(format!("{}: {call}; give one with --answers", rule.display()));
    }
    let out = result.map_err(|e| format!("{}: {}", rule.display(), e.message))?;
    println!("{}", pretty(&Json::Object(out), ""));
    Ok(())
}

/// JSON text with a line for each member and element, indented by two spaces.
fn pretty(v: &Json, indent: &str) -> String {
    let inner = format!("{indent}  ");
    let (open, close, parts): (_, _, Vec<String>) = match v {
        Json::Array(xs) if !xs.is_empty() => ('[', ']', xs.iter().map(|x| pretty(x, &inner)).collect()),
        Json::Object(o) if !o.is_empty() => {
            ('{', '}', o.iter().map(|(k, x)| format!("{}: {}", Json::from(k.as_str()), pretty(x, &inner))).collect())
        }
        _ => return v.to_string(),
    };
    format!("{open}\n{inner}{}\n{indent}{close}", parts.join(&format!(",\n{inner}")))
}

/// The rule, ready to evaluate; None after printing its problems to stderr.
fn load(rule: &Path, source: &str, functions: &jet::Functions) -> Result<Option<jet::Program>, String> {
    let at = |e: jet::JetError| format!("{}: {e}", rule.display());
    let problems = jet::validate(source, functions).map_err(at)?;
    if !problems.is_empty() {
        print_problems(rule, &problems, &mut std::io::stderr());
        return Ok(None);
    }
    jet::Program::with_functions(source, functions).map(Some).map_err(at)
}

/// An input given that the rule doesn't have. The runtimes ignore those, which hides a typo in
/// the name of an input with a default.
fn unknown_input<'a>(program: &jet::Program, inputs: &'a Json) -> Option<&'a str> {
    let names = program.input_names();
    inputs.as_object()?.keys().map(String::as_str).find(|k| !names.contains(k))
}

// ------------------------------------------------------------------ test

struct TestFile {
    rule: PathBuf,
    answers: Answers,
    tests: Vec<Test>,
}

struct Test {
    name: String,
    inputs: Json,
    answers: Answers,
    expect: Expect,
}

enum Expect {
    /// These outputs; others the rule has are not compared.
    Outputs(Object),
    /// A runtime error whose message contains this.
    Error(String),
}

impl TestFile {
    fn read(path: &Path, t: &TargetFile) -> Result<TestFile, String> {
        let v = read_json(path)?;
        TestFile::parse(path, &v, t).map_err(|e| format!("{}: {e}", path.display()))
    }

    fn parse(path: &Path, v: &Json, t: &TargetFile) -> Result<TestFile, String> {
        let top = v.as_object().ok_or("expected an object")?;
        known_keys(top, &["$schema", "rule", "functions", "tests"])?;
        let rule = match top.get("rule") {
            Some(r) => path.with_file_name("").join(r.as_str().ok_or("rule: expected a path")?),
            None => match path.to_string_lossy().strip_suffix(".jet.test.json") {
                Some(stem) => PathBuf::from(format!("{stem}.jet.json")),
                None => return Err("add \"rule\", the rule to test, or name this file after it: name.jet.test.json for name.jet.json".into()),
            },
        };
        let tests = top.get("tests").and_then(Json::as_array).filter(|l| !l.is_empty()).ok_or("tests: expected a list of tests")?;
        let tests = tests.iter().enumerate().map(|(i, v)| read_test(v, t).map_err(|e| format!("tests[{i}]: {e}")));
        Ok(TestFile { rule, answers: functions_of(top, t)?, tests: tests.collect::<Result<_, _>>()? })
    }
}

fn read_test(v: &Json, t: &TargetFile) -> Result<Test, String> {
    let o = v.as_object().ok_or("expected an object")?;
    known_keys(o, &["name", "inputs", "functions", "outputs", "error"])?;
    let expect = match (o.get("outputs"), o.get("error")) {
        (Some(Json::Object(out)), None) if !out.is_empty() => Expect::Outputs(out.clone()),
        (Some(_), None) => return Err("outputs: expected an object with at least one output".into()),
        (None, Some(Json::Bool(true))) => Expect::Error(String::new()),
        (None, Some(Json::String(s))) => Expect::Error(s.clone()),
        (None, Some(_)) => return Err("error: expected true, or a part of the message".into()),
        _ => return Err("expected either \"outputs\" or \"error\"".into()),
    };
    Ok(Test {
        name: o.get("name").and_then(Json::as_str).ok_or("name: expected a string")?.to_string(),
        inputs: o.get("inputs").cloned().unwrap_or_else(|| Json::Object(Object::new())),
        answers: functions_of(o, t)?,
        expect,
    })
}

fn functions_of(o: &Object, t: &TargetFile) -> Result<Answers, String> {
    match o.get("functions") {
        Some(v) => read_answers(v, t).map_err(|e| format!("functions: {e}")),
        None => Ok(Answers::new()),
    }
}

fn known_keys(o: &Object, known: &[&str]) -> Result<(), String> {
    match o.keys().find(|k| !known.contains(&k.as_str())) {
        Some(k) => Err(format!("unknown key '{k}' (one of {})", known.join(", "))),
        None => Ok(()),
    }
}

/// Runs the test files named (or in the folders named). With none, every test file next to one of
/// the target file's rules; without a target file, the current folder's.
pub fn test(paths: &[PathBuf], t: &TargetFile) -> Result<(), String> {
    let rules = if paths.is_empty() { t.rule_files()? } else { Vec::new() };
    let mut files = Vec::new();
    if paths.is_empty() {
        // The folders rather than the rules' own test files, so that a test file whose rule was
        // renamed or removed fails instead of being skipped.
        let mut dirs: Vec<PathBuf> = rules.iter().map(|r| r.with_file_name("")).collect();
        if t.rules.is_empty() {
            dirs.push(t.dir());
        }
        dirs.sort();
        dirs.dedup();
        for d in &dirs {
            files.extend(test_files_in(d)?);
        }
        if files.is_empty() {
            return Err(format!("no tests: no {TEST_FILES} next to the rules"));
        }
    }
    for p in paths {
        if p.is_dir() {
            let found = test_files_in(p)?;
            if found.is_empty() {
                return Err(format!("{}: no {TEST_FILES} here", p.display()));
            }
            files.extend(found);
        } else {
            files.push(p.clone());
        }
    }

    let (mut total, mut failed, mut broken) = (0, 0, 0);
    let mut tested = Vec::new();
    for path in &files {
        let file = match TestFile::read(path, t) {
            Ok(f) => f,
            Err(e) => {
                eprintln!("{e}");
                broken += 1;
                continue;
            }
        };
        tested.extend(file.rule.canonicalize());
        total += file.tests.len();
        let bad = run_tests(path, &file, t).unwrap_or_else(|e| {
            if !e.is_empty() {
                eprintln!("{e}");
            }
            eprintln!("{}: the rule doesn't load, so its tests can't run", path.display());
            file.tests.len()
        });
        if bad == 0 {
            println!("{}: {} passed", path.display(), count(file.tests.len(), "test"));
        }
        failed += bad;
    }
    for rule in rules.iter().filter(|r| r.canonicalize().map_or(true, |r| !tested.contains(&r))) {
        println!("{}: no tests", rule.display());
    }
    println!("{}, {failed} failed", count(total, "test"));
    if broken > 0 {
        return Err(format!("{} couldn't be read", count(broken, "test file")));
    }
    if failed > 0 {
        return Err(String::new());
    }
    Ok(())
}

fn test_files_in(dir: &Path) -> Result<Vec<PathBuf>, String> {
    let read = if dir.as_os_str().is_empty() { Path::new(".") } else { dir };
    let entries = std::fs::read_dir(read).map_err(|e| format!("{}: cannot read: {e}", read.display()))?;
    let mut found: Vec<PathBuf> = entries
        .filter_map(|e| e.ok().map(|e| dir.join(e.file_name())))
        .filter(|p| p.is_file() && p.file_name().is_some_and(|n| wildcard(TEST_FILES, &n.to_string_lossy())))
        .collect();
    found.sort();
    Ok(found)
}

/// Runs a file's tests, printing what failed. Returns how many did; an error (its message empty
/// if already printed) means the rule doesn't load.
fn run_tests(path: &Path, file: &TestFile, t: &TargetFile) -> Result<usize, String> {
    let source = std::fs::read_to_string(&file.rule).map_err(|e| format!("{}: cannot read: {e}", file.rule.display()))?;
    let mut failed = 0;
    for test in &file.tests {
        // A test's own answers go first, then the file's.
        let (functions, unanswered) = answered(t, &[&test.answers, &file.answers])?;
        let Some(program) = load(&file.rule, &source, &functions)? else { return Err(String::new()) };
        let mut problems = Vec::new();
        if let Some(name) = unknown_input(&program, &test.inputs) {
            problems.push(format!("the rule has no input '{name}'"));
        }
        let result = program.evaluate(&test.inputs);
        let unanswered = unanswered.lock().unwrap().take();
        match (unanswered, result, &test.expect) {
            (Some(call), _, _) => problems.push(format!("{call}; add one to \"functions\"")),
            (None, Ok(out), Expect::Outputs(want)) => {
                for (name, w) in want.iter() {
                    match out.get(name) {
                        Some(got) if same(w, got) => {}
                        Some(got) => problems.push(format!("{name}: expected {w}, got {got}")),
                        None => problems.push(format!("the rule has no output '{name}'")),
                    }
                }
            }
            (None, Err(e), Expect::Outputs(_)) => problems.push(e.message),
            (None, Ok(_), Expect::Error(_)) => problems.push("expected an error, but it evaluates".into()),
            (None, Err(e), Expect::Error(want)) if !e.message.contains(want) => {
                problems.push(format!("expected an error with '{want}', got '{}'", e.message));
            }
            (None, Err(_), Expect::Error(_)) => {}
        }
        for p in &problems {
            println!("{}: {}: {p}", path.display(), test.name);
        }
        failed += usize::from(!problems.is_empty());
    }
    Ok(failed)
}

/// Equal JSON values. Whole numbers compare exactly and by value (3 is 3.0); a fraction may
/// differ by a billionth, so that 0.1 + 0.2 is the 0.3 people write.
fn same(want: &Json, got: &Json) -> bool {
    match (want, got) {
        (Json::Array(a), Json::Array(b)) => a.len() == b.len() && a.iter().zip(b).all(|(a, b)| same(a, b)),
        (Json::Object(a), Json::Object(b)) => a.len() == b.len() && a.iter().all(|(k, a)| b.get(k).is_some_and(|b| same(a, b))),
        _ => match (want.as_f64(), got.as_f64()) {
            (Some(a), Some(b)) if want.as_i64().is_none() || got.as_i64().is_none() => {
                a == b || (a - b).abs() <= 1e-9 * a.abs().max(b.abs()).max(1.0)
            }
            _ => want == got,
        },
    }
}
