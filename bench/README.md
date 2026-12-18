# Benchmarks

Every runtime is measured on the same rules in [`cases/`](cases), so the
numbers can be compared across languages and across commits.

```sh
npm run bench                      # generate, run C++ and JavaScript, print a table
bench/run.sh dist build/bench orders   # only cases whose file name contains "orders"
python3 bench/report.py show build/bench
python3 bench/report.py compare build/bench-base build/bench   # change between two runs
```

The C++ benchmarks need CMake; Google Benchmark and nlohmann/json are used
from the system if installed, otherwise downloaded. The JavaScript ones need
Node 22 and install [mitata](https://github.com/evanwashere/mitata) into
`bench/js`.

## What is measured

Each case is measured in two phases:

- **load**: parse the program's JSON text and type check it, the way a
  device does when new rules arrive. Done rarely, but on small devices it
  should still be quick and light.
- **evaluate**: run the loaded program on inputs that are already parsed.
  This is the hot path, run many times per load.

And memory, per run of a phase:

- C++: a counting `operator new` gives the number of allocations
  (`allocs`), the bytes allocated in total (`allocated`) and the most bytes in
  use at once (`peak`). These are exact, so any change is real.
- JavaScript: mitata's heap growth per iteration (`heap/op`). It depends on
  the garbage collector, so treat it as a rough guide.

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

[`bench.yml`](../.github/workflows/bench.yml) runs on every pull request. It
generates the runtimes from both the pull request and its base, measures both
with this branch's harness on the same runner, and writes the change to the
job summary. A figure more than 10% worse gets a warning on the pull request
but doesn't fail the check: shared runners are noisy, so re-run before
trusting a time change. Allocation counts don't depend on the machine.

## First results

C++ (g++ 13, Release) and Node 22 on a 4-core cloud container, 2026-12-18.
Times are means; your machine will differ, but the ratios hold.

| Case | Phase | C++ | JavaScript |
|------|-------|----:|-----------:|
| shipping | load | 21 µs, 249 allocs | 173 µs |
| shipping | evaluate | 1.3 µs, 21 allocs | 1.4 µs |
| checkout | load | 84 µs, 724 allocs | 346 µs |
| checkout | evaluate | 8.0 µs, 78 allocs | 6.4 µs |
| orders-10k | load | 44 µs, 464 allocs | 215 µs |
| orders-10k | evaluate | 10.3 ms, 89k allocs, 9.2 MiB | 9.9 ms |
| top-sellers-10k | evaluate | 8.2 ms, 89k allocs, 9.4 MiB | 8.7 ms |

What stands out:

- C++ is no faster than JavaScript at evaluating, and allocates about 9
  allocations and 950 bytes per order in the 10k cases. Converting the
  inputs into the runtime's values and copying them is the likely cost.
- Loading in JavaScript takes 5 to 8 times longer than in C++.
