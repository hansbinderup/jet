#!/usr/bin/env python3
"""Benchmarks the Python runtime on bench/cases. Standard library only.

  python3 bench/python/bench.py [--runtime dist/python/jet_lang_runtime.py] [--json out.json] [filter]

Times "load" and "evaluate" with timeit (the median of several rounds, each
long enough to be steady), and measures the peak memory of one run of each
with tracemalloc ("peak").
"""
import argparse
import copy
import gc
import importlib.util
import json
import math
import statistics
import sys
import timeit
import tracemalloc
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def scaled(case):
    """Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id"."""
    inputs = copy.deepcopy(case["inputs"])
    for key, n in case.get("scale", {}).items():
        src = inputs[key]
        out = []
        for i in range(n):
            item = dict(src[i % len(src)])
            if isinstance(item.get("id"), int):
                item["id"] += i // len(src) * len(src)
            out.append(item)
        inputs[key] = out
    return inputs


def close(a, b):
    """Deep equality where numbers compare with a small relative tolerance."""
    num = (int, float)
    if isinstance(a, num) and isinstance(b, num) and not isinstance(a, bool) and not isinstance(b, bool):
        return a == b or math.isclose(a, b, rel_tol=1e-9)
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(close(x, y) for x, y in zip(a, b))
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(close(a[k], b[k]) for k in a)
    return a == b and type(a) is type(b)


def time_ns(fn, rounds=7, min_seconds=0.2):
    """Median time per call, in nanoseconds."""
    timer = timeit.Timer(fn)
    number, _ = timer.autorange()
    number = max(1, int(number * min_seconds / 0.2))
    return statistics.median(timer.repeat(repeat=rounds, number=number)) / number * 1e9


def peak_bytes(fn):
    gc.collect()
    tracemalloc.start()
    fn()
    _, peak = tracemalloc.get_traced_memory()
    tracemalloc.stop()
    return peak


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("filter", nargs="?", default="")
    ap.add_argument("--runtime", default=str(ROOT / "dist" / "python" / "jet_lang_runtime.py"))
    ap.add_argument("--json")
    args = ap.parse_args()

    spec = importlib.util.spec_from_file_location("jet_lang_runtime", args.runtime)
    jet = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(jet)

    results = []
    for f in sorted((ROOT / "bench" / "cases").glob("*.json")):
        if args.filter not in f.name:
            continue
        case = json.loads(f.read_text())
        text = json.dumps(case["program"])
        inputs = scaled(case)
        program = jet.Program(text)
        got = program.evaluate(inputs)
        if not close(got, case["outputs"]):
            sys.exit(f"{case['name']}: outputs differ from the case file:\n  got  {json.dumps(got)}\n  want {json.dumps(case['outputs'])}")

        for phase, fn in (("load", lambda: jet.Program(text)), ("evaluate", lambda: program.evaluate(inputs))):
            ns = time_ns(fn)
            peak = peak_bytes(fn)
            results.append({"case": case["name"], "phase": phase, "ns": ns, "peak_bytes": peak})
            print(f"{case['name']:<18} {phase:<9} {ns / 1e3:>12,.1f} µs  peak {peak / 1024:>10,.1f} KiB", flush=True)

    if args.json:
        Path(args.json).write_text(json.dumps({"runtime": "python", "python": sys.version.split()[0], "results": results}, indent=2) + "\n")


if __name__ == "__main__":
    main()
