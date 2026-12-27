//! Benchmarks the Rust runtime on bench/cases.
//!
//! Times "load", "evaluate" and "json" (inputs and outputs as JSON text) as the median of several rounds, each long
//! enough to be steady. A counting global allocator gives, for one more run
//! of each, the allocations, bytes allocated and peak bytes in use.
use std::alloc::{GlobalAlloc, Layout, System};
use std::hint::black_box;
use std::path::Path;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering::Relaxed};
use std::time::{Duration, Instant};

use jet_lang_runtime::{Json, Object, Program};

struct Counting;
static COUNTING: AtomicBool = AtomicBool::new(false);
static ALLOCS: AtomicUsize = AtomicUsize::new(0);
static BYTES: AtomicUsize = AtomicUsize::new(0);
static LIVE: AtomicUsize = AtomicUsize::new(0);
static PEAK: AtomicUsize = AtomicUsize::new(0);

unsafe impl GlobalAlloc for Counting {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        if COUNTING.load(Relaxed) {
            ALLOCS.fetch_add(1, Relaxed);
            BYTES.fetch_add(layout.size(), Relaxed);
            let live = LIVE.fetch_add(layout.size(), Relaxed) + layout.size();
            PEAK.fetch_max(live, Relaxed);
        }
        System.alloc(layout)
    }
    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        if COUNTING.load(Relaxed) {
            // Blocks allocated before counting started can be freed while counting.
            let _ = LIVE.fetch_update(Relaxed, Relaxed, |l| Some(l.saturating_sub(layout.size())));
        }
        System.dealloc(ptr, layout)
    }
    unsafe fn realloc(&self, ptr: *mut u8, layout: Layout, new_size: usize) -> *mut u8 {
        if COUNTING.load(Relaxed) {
            ALLOCS.fetch_add(1, Relaxed);
            BYTES.fetch_add(new_size, Relaxed);
            let _ = LIVE.fetch_update(Relaxed, Relaxed, |l| Some(l.saturating_sub(layout.size())));
            let live = LIVE.fetch_add(new_size, Relaxed) + new_size;
            PEAK.fetch_max(live, Relaxed);
        }
        System.realloc(ptr, layout, new_size)
    }
}

#[global_allocator]
static GLOBAL: Counting = Counting;

/// Allocations, bytes allocated and peak bytes in use during one call of `f`.
fn memory<F: FnMut()>(mut f: F) -> (usize, usize, usize) {
    for c in [&ALLOCS, &BYTES, &LIVE, &PEAK] {
        c.store(0, Relaxed);
    }
    COUNTING.store(true, Relaxed);
    f();
    COUNTING.store(false, Relaxed);
    (ALLOCS.load(Relaxed), BYTES.load(Relaxed), PEAK.load(Relaxed))
}

/// Median nanoseconds per call over 7 rounds of at least 100 ms each.
fn time_ns<F: FnMut()>(mut f: F) -> f64 {
    let mut n = 1u64;
    loop {
        let t = Instant::now();
        for _ in 0..n {
            f();
        }
        if t.elapsed() >= Duration::from_millis(100) {
            break;
        }
        n *= 2;
    }
    let mut rounds: Vec<f64> = (0..7)
        .map(|_| {
            let t = Instant::now();
            for _ in 0..n {
                f();
            }
            t.elapsed().as_nanos() as f64 / n as f64
        })
        .collect();
    rounds.sort_by(|a, b| a.partial_cmp(b).unwrap());
    rounds[3]
}

/// Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".
fn scaled(case: &Json) -> Json {
    let mut inputs: Object = case["inputs"].as_object().unwrap().clone();
    for (key, n) in case["scale"].as_object().into_iter().flat_map(Object::iter) {
        let src = inputs[key.as_str()].as_array().unwrap().clone();
        let list: Vec<Json> = (0..n.as_i64().unwrap() as usize)
            .map(|i| match &src[i % src.len()] {
                Json::Object(item) => {
                    let mut item = item.clone();
                    if let Some(id) = item["id"].as_i64() {
                        item.insert("id", id + (i / src.len() * src.len()) as i64);
                    }
                    item.into()
                }
                other => other.clone(),
            })
            .collect();
        inputs.insert(key.as_str(), list);
    }
    inputs.into()
}

/// Deep equality where numbers compare with a small relative tolerance.
fn close(a: &Json, b: &Json) -> bool {
    match (a, b) {
        (Json::Array(x), Json::Array(y)) => x.len() == y.len() && x.iter().zip(y).all(|(p, q)| close(p, q)),
        (Json::Object(x), Json::Object(y)) => x.len() == y.len() && x.iter().all(|(k, v)| y.get(k).map_or(false, |w| close(v, w))),
        _ => match (a.as_f64(), b.as_f64()) {
            (Some(x), Some(y)) => x == y || (x - y).abs() <= 1e-9 * x.abs().max(y.abs()),
            _ => a == b,
        },
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let mut json_out = None;
    let mut rest = vec![];
    let mut it = args.into_iter();
    while let Some(a) = it.next() {
        if a == "--json" {
            json_out = it.next();
        } else {
            rest.push(a);
        }
    }
    let dir = rest.first().expect("usage: bench <cases dir> [--json out.json] [filter]");
    let filter = rest.get(1).cloned().unwrap_or_default();

    let mut files: Vec<_> = std::fs::read_dir(dir)
        .unwrap()
        .map(|e| e.unwrap().path())
        .filter(|p| p.extension().map_or(false, |e| e == "json") && p.file_name().unwrap().to_string_lossy().contains(&filter))
        .collect();
    files.sort();

    let mut results = vec![];
    for f in files {
        let case = Json::parse(&std::fs::read_to_string(&f).unwrap()).unwrap();
        let name = case["name"].as_str().unwrap().to_string();
        let text = case["program"].to_string();
        let inputs = scaled(&case);
        let inputs_text = inputs.to_string();
        let program = Program::new(&text).unwrap_or_else(|e| panic!("{name}: {e}"));
        let got = Json::Object(program.evaluate(&inputs).unwrap_or_else(|e| panic!("{name}: {e}")));
        if !close(&got, &case["outputs"]) {
            eprintln!("{name}: outputs differ from the case file:\n  got  {got}\n  want {}", case["outputs"]);
            std::process::exit(1);
        }

        let mut run = |phase: &str, f: &mut dyn FnMut()| {
            let ns = time_ns(&mut *f);
            let (allocs, bytes, peak) = memory(&mut *f);
            println!("{name:<18} {phase:<9} {:>12.1} µs  {allocs:>8} allocs  {:>10.1} KiB  peak {:>10.1} KiB", ns / 1e3, bytes as f64 / 1024.0, peak as f64 / 1024.0);
            results.push(Json::object([
                ("case", name.as_str().into()),
                ("phase", phase.into()),
                ("ns", ns.into()),
                ("allocs", allocs.into()),
                ("bytes", bytes.into()),
                ("peak_bytes", peak.into()),
            ]));
        };
        run("load", &mut || {
            black_box(Program::new(black_box(&text)).unwrap());
        });
        run("evaluate", &mut || {
            black_box(program.evaluate(black_box(&inputs)).unwrap());
        });
        run("json", &mut || {
            black_box(program.evaluate_text(black_box(&inputs_text)).unwrap());
        });
    }

    if let Some(path) = json_out {
        let doc = Json::object([("runtime", "rust".into()), ("results", results.into())]);
        std::fs::write(Path::new(&path), format!("{doc}\n")).unwrap();
    }
}
