#!/usr/bin/env python3
"""Turns benchmark result files into Markdown tables, and compares two runs.

  python3 bench/report.py show cpp.json js.json
  python3 bench/report.py compare --threshold 10 base/ head/

Reads Google Benchmark JSON (C++) and the shared format the other runtimes
write: {"runtime": "js", "results": [{"case", "phase", "ns", ...}]}.
A directory argument means every *.json file in it.

compare prints the change per benchmark and a ::warning:: line for GitHub
Actions for every time or memory figure that got worse by more than the
threshold, in percent. It exits 1 only with --fail.
"""
import argparse
import json
import sys
from pathlib import Path

# Memory columns: name in the row -> heading.
MEMORY = {"bytes": "allocated", "peak_bytes": "peak", "allocs": "allocs", "heap_bytes": "heap/op"}


def rows_from(path):
    data = json.loads(Path(path).read_text())
    if "benchmarks" in data:  # Google Benchmark
        runs = data["benchmarks"]
        # With --benchmark_repetitions, prefer the median of the repetitions.
        if any(b.get("aggregate_name") == "median" for b in runs):
            runs = [b for b in runs if b.get("aggregate_name") == "median"]
        scale = {"ns": 1, "us": 1e3, "ms": 1e6, "s": 1e9}
        for b in runs:
            case, phase = b["run_name"].split("/", 1)
            row = {"runtime": "cpp", "case": case, "phase": phase, "ns": b["real_time"] * scale[b["time_unit"]]}
            for key in ("bytes", "peak_bytes", "allocs"):
                if key in b:
                    row[key] = b[key]
            yield row
    else:
        for r in data["results"]:
            yield {"runtime": data["runtime"], **{k: v for k, v in r.items() if v is not None}}


def load(paths):
    rows = []
    for p in paths:
        p = Path(p)
        for f in sorted(p.glob("*.json")) if p.is_dir() else [p]:
            rows.extend(rows_from(f))
    return rows


def key(r):
    return (r["case"], r["phase"], r["runtime"])


def fmt_time(ns):
    for unit, size in (("s", 1e9), ("ms", 1e6), ("µs", 1e3)):
        if ns >= size:
            return f"{ns / size:.3g} {unit}"
    return f"{ns:.3g} ns"


def fmt_bytes(n):
    for unit, size in (("MiB", 1 << 20), ("KiB", 1 << 10)):
        if n >= size:
            return f"{n / size:.3g} {unit}"
    return f"{n:.0f} B"


def fmt(col, v):
    if v is None:
        return ""
    if col == "ns":
        return fmt_time(v)
    if col == "allocs":
        return f"{v:,.0f}"
    return fmt_bytes(v)


def label(r):
    return [r["case"], r["phase"], r["runtime"]]


def show(rows):
    cols = ["ns"] + [c for c in MEMORY if any(c in r for r in rows)]
    print("| case | phase | runtime | time | " + " | ".join(MEMORY[c] for c in cols[1:]) + " |")
    print("|---|---|---|---:|" + "---:|" * (len(cols) - 1))
    for r in sorted(rows, key=key):
        print("| " + " | ".join(label(r) + [fmt(c, r.get(c)) for c in cols]) + " |")


def compare(base_rows, head_rows, threshold):
    base = {key(r): r for r in base_rows}
    cols = ["ns"] + [c for c in MEMORY if any(c in r for r in head_rows)]
    worse = []
    print("| case | phase | runtime | " + " | ".join(("time" if c == "ns" else MEMORY[c]) for c in cols) + " |")
    print("|---|---|---|" + "---:|" * len(cols))
    for h in sorted(head_rows, key=key):
        b = base.get(key(h))
        cells = []
        for c in cols:
            if c not in h:
                cells.append("")
                continue
            if not b or not b.get(c):
                cells.append(f"{fmt(c, h[c])} (new)")
                continue
            change = (h[c] - b[c]) / b[c] * 100
            mark = ""
            # heap/op in JavaScript depends on the garbage collector, so only warn on the exact counters and time.
            if change > threshold and c != "heap_bytes":
                mark = " ⚠️"
                worse.append(f"{' '.join(label(h))}: {MEMORY.get(c, 'time')} {fmt(c, b[c])} -> {fmt(c, h[c])} ({change:+.0f}%)")
            cells.append(f"{fmt(c, h[c])} ({change:+.0f}%){mark}")
        print("| " + " | ".join(label(h) + cells) + " |")
    print()
    if worse:
        print(f"**{len(worse)} figure(s) got more than {threshold:g}% worse.** Shared CI runners are noisy, so re-run before trusting a time change; allocation counts are exact.")
        for w in worse:
            print(f"::warning title=Benchmark regression::{w}", file=sys.stderr)
    else:
        print(f"No figure got more than {threshold:g}% worse.")
    return worse


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("show", help="print results as a Markdown table")
    s.add_argument("files", nargs="+")
    c = sub.add_parser("compare", help="compare a base run with a head run")
    c.add_argument("base")
    c.add_argument("head")
    c.add_argument("--threshold", type=float, default=10)
    c.add_argument("--fail", action="store_true", help="exit 1 if anything got worse than the threshold")
    a = ap.parse_args()
    if a.cmd == "show":
        show(load(a.files))
    else:
        worse = compare(load([a.base]), load([a.head]), a.threshold)
        sys.exit(1 if worse and a.fail else 0)


if __name__ == "__main__":
    main()
