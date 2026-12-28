//! Runs cases for fuzz/compare/compare.py, which explains the protocol, on the Rust runtime.
use jet_lang_runtime::{validate, Functions, Json, Problem, Program};
use std::io::{BufRead, Write};

fn functions() -> Functions {
    Functions::new()
        .add("limit", "double, double, double -> double", |a| {
            let f = |i: usize| a[i].as_f64().unwrap_or(f64::NAN);
            let (x, lo, hi) = (f(0), f(1), f(2));
            Ok(if x < lo { lo } else if x > hi { hi } else { x }.into())
        })
        .add("count_keys", "json -> int", |a| {
            Ok(a[0].as_object().map_or_else(|| a[0].as_array().map_or(0, Vec::len), |o| o.len()).into())
        })
        .add("echo", "json -> json", |a| Ok(a[0].clone()))
        .add("bad_result", "int -> int", |_| Ok("oops".into()))
        .add("boom", "int -> int", |_| Err("boom".into()))
}

fn problem(p: &Problem) -> Json {
    let mut members = vec![("code", p.code.to_string().into()), ("message", p.message.clone().into()), ("path", p.path.clone().into())];
    if let (Some(line), Some(column)) = (p.line, p.column) {
        members.push(("line", line.into()));
        members.push(("column", column.into()));
    }
    if let Some(hint) = &p.hint {
        members.push(("hint", hint.clone().into()));
    }
    Json::object(members)
}

fn run(program: &str, inputs: &str, max_work: u64, functions: &Functions) -> String {
    let one = |key: &str, value: Json| Json::object([(key, value)]).to_string();
    let problems = match validate(program, functions) {
        Ok(problems) => problems,
        Err(e) => return one("crash", e.to_string().into()),
    };
    if !problems.is_empty() {
        return one("problems", Json::Array(problems.iter().map(problem).collect()));
    }
    match Program::with_functions(program, functions) {
        Err(e) => one("crash", e.to_string().into()),
        Ok(program) => match program.with_max_work(max_work).evaluate_text(inputs) {
            Ok(outputs) => format!("{{\"outputs\":{outputs}}}"),
            Err(e) => one("error", e.to_string().into()),
        },
    }
}

fn main() {
    let functions = functions();
    let mut out = std::io::stdout().lock();
    for line in std::io::stdin().lock().lines() {
        let line = line.expect("UTF-8");
        let [program, inputs, max_work] = line.split('\t').collect::<Vec<_>>()[..] else { panic!("two tabs") };
        writeln!(out, "{}", run(program, inputs, max_work.parse().expect("a number"), &functions)).expect("stdout");
        out.flush().expect("stdout");
    }
}
