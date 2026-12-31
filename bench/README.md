# Benchmarks

Every runtime is measured on the same rules in [`cases/`](cases), so the
numbers can be compared across languages and across commits.

```sh
npm run bench                          # generate, run every runtime, print a table
bench/run.sh dist build/bench orders   # only cases whose file name contains "orders"
RUNTIMES="cpp rust" bench/run.sh       # only some runtimes
python3 bench/report.py show build/bench
python3 bench/report.py compare build/bench-base build/bench   # change between two runs
```

A runtime whose tools aren't installed is skipped.

## The charts in the docs

The [Performance page](../docs/guide/performance.md) has two overviews,
generated from one run: the [Jet runtimes](../docs/guide/performance.md#jet-runtimes), with
[`docs/assets/benchmarks.svg`](../docs/assets/benchmarks.svg), and
[micro-jet](../docs/guide/performance.md#micro-jet), with
[`docs/assets/benchmarks-micro.svg`](../docs/assets/benchmarks-micro.svg).
After a change that moves the numbers, run every runtime on one machine and
regenerate them:

```sh
npm run bench
npm run bench:readme       # or: python3 bench/readme.py build/bench --machine "an M2 MacBook Air"
```

The main README shows the first chart from the same file. Commit the SVGs and
the page together. Only the parts between
`<!-- bench:start -->` and `<!-- bench:end -->`, and between
`<!-- bench-micro:start -->` and `<!-- bench-micro:end -->`, are rewritten.

| Runtime | Harness | Needs |
|---------|---------|-------|
| C++ | [Google Benchmark](https://github.com/google/benchmark) (`bench/cpp`) | CMake; Google Benchmark from the system, or downloaded |
| JavaScript | [mitata](https://github.com/evanwashere/mitata) (`bench/js`) | Node 22 |
| Python | `timeit` and `tracemalloc` (`bench/python`) | Python 3.10+ |
| Rust | a small timer and a counting allocator (`bench/rust`) | cargo |
| C# | `Stopwatch` and `GC.GetAllocatedBytesForCurrentThread` (`bench/csharp`) | .NET 8 SDK |
| Kotlin | `System.nanoTime` and `ThreadMXBean.getThreadAllocatedBytes` (`bench/kotlin`) | Gradle and JDK 17+ |
| Swift | a small timer (`bench/swift`) | a Swift toolchain |
| Dart | a small timer, compiled ahead of time as Flutter does for release builds (`bench/dart`) | the Dart SDK |
| micro-jet | a small timer, and the smallest buffer that works (`bench/micro`) | CMake and a C and C++ compiler; nlohmann/json from the system, or downloaded |

Python, Rust, C#, Kotlin, Swift, Dart and micro-jet use small hand-written harnesses (median of 7 rounds of
at least 100 ms each) instead of pytest-benchmark, criterion,
BenchmarkDotNet or JMH: they build in seconds, need no extra packages and write the
shared result format directly.

## What is measured

Each case is measured in two phases:

- **load**: parse the program's JSON text and type check it, the way a
  device does when new rules arrive. Done rarely, but on small devices it
  should still be quick and light.
- **evaluate**: run the loaded program on inputs that are already parsed.
  This is the hot path, run many times per load.

And memory, per run of a phase:

| Column | Meaning | Runtimes |
|--------|---------|----------|
| `allocs` | number of allocations | C++, Rust (exact) |
| `allocated` | bytes allocated in total | C++, Rust, C#, Kotlin (exact) |
| `peak` | most bytes in use at once | C++, Rust (exact), Python (tracemalloc) |
| `heap/op` | heap growth per iteration | JavaScript (depends on the garbage collector, so a rough guide) |

micro-jet never allocates, so its `allocs` is always 0 and its `peak` is the
smallest buffer that works, found by trying sizes: for load, the buffer
`microjet_load_json` needs (the program and its scratch space while it loads),
and for evaluate, the arena a run needs for its inputs, outputs and the lists
and strings made on the way. Its load results also carry `program_bytes`, what
the loaded program keeps.

micro-jet has no JSON document type, so "inputs that are already parsed" means
inputs already set on a run, which it can evaluate again and again; that is
its `evaluate`. Its extra phase `json` is the whole round from text: start a
run, read the inputs from JSON text, evaluate and write the outputs as JSON.
The C++ and Rust harnesses measure that round too. `report.py show` lists it; the runtimes' chart
in the main README doesn't.

Before timing, every harness checks that the program gives the case's
`outputs`, so a benchmark never measures a broken run.

## Cases

| Case | Size | What it does |
|------|------|--------------|
| [`shipping`](cases/shipping.json) | small | the shipping fee rule from `examples/`, 3 orders |
| [`checkout`](cases/checkout.json) | medium | tiers, coupons, VAT and shipping, 13 steps over 12 cart lines |
| [`orders-10k`](cases/orders-10k.json) | heavy | filter, map, count, any, all and max over 10,000 orders |
| [`top-sellers-10k`](cases/top-sellers-10k.json) | heavy | sort_by, take, distinct, sort and string building over 10,000 orders |

A case file holds:

- `program`: the Jet program.
- `inputs`: the inputs. `scale` makes them bigger: `{"orders": 10000}`
  repeats the `orders` list up to 10,000 elements, and copy *k* of the list
  adds *k* × its length to each element's `id`, so ids stay unique.
- `outputs`: what the program must return (numbers compare within a relative
  1e-9, since sums can round differently between languages).

To add a case, write the file with `program`, `inputs` and the expected
`outputs`, and check it with `npm run bench`.

## In CI

Benchmarks don't run on pull requests. Start
[`bench.yml`](../.github/workflows/bench.yml) by hand from the Actions tab
(**Benchmarks**, then **Run workflow**) on the branch to measure. It
generates the runtimes from that branch and from **compare with** (`main` by
default; leave it empty to only measure), measures both with the branch's
harness on the same runner, and writes the change to the job summary.
Figures more than 10% worse get a warning. Shared runners are noisy, so
re-run before trusting a time change; allocation counts don't depend on the
machine.

## First results

The first five runtimes on a 4-core cloud container, 2026-12-18 (g++ 13 Release,
Node 22, Python 3.13, Rust stable, .NET 8). Your machine will differ, but the
ratios hold.

Evaluate, the hot path:

| Case | C++ | Rust | C# | JavaScript | Python |
|------|----:|-----:|---:|-----------:|-------:|
| shipping | 1.4 µs, 21 allocs | 2.3 µs, 57 allocs | 3.1 µs | 1.5 µs | 7.9 µs |
| checkout | 7.8 µs, 78 allocs | 15 µs, 317 allocs | 17 µs | 7.7 µs | 35 µs |
| orders-10k | 10 ms, 89k allocs, 9.2 MiB | 19 ms, 280k allocs, 14 MiB | 19 ms, 22 MiB | 11 ms | 48 ms |
| top-sellers-10k | 7.9 ms, 89k allocs, 9.4 MiB | 16 ms, 288k allocs, 15 MiB | 49 ms, 18 MiB | 12 ms | 21 ms |

Load (parse and check):

| Case | C++ | Rust | C# | JavaScript | Python |
|------|----:|-----:|---:|-----------:|-------:|
| shipping | 22 µs | 24 µs | 23 µs | 30 to 170 µs | 220 µs |
| checkout | 84 µs | 86 µs | 176 µs | 350 to 550 µs | 670 µs |

What stands out:

- The compiled runtimes are no faster than JavaScript at evaluating. C++
  makes about 9 allocations per order in the 10k cases and Rust about 28, so
  converting the inputs into the runtime's own values, and copying them, is
  the likely cost.
- C# is slow at `top-sellers-10k` (sorting), slower even than Python.
- Loading in JavaScript is 5 to 10 times slower than in C++ and varies a lot
  between runs.
