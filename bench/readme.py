#!/usr/bin/env python3
"""Draws the benchmark overview for the main README from a benchmark run.

  python3 bench/readme.py build/bench --machine "a 4-core cloud container"

Reads the result files that bench/run.sh writes (see report.py), then:

- writes docs/assets/benchmarks.svg: evaluate time per case, one bar per
  runtime, fastest first, each bar labelled with its runtime, time and how
  many times slower than the fastest it is;
- replaces the part of README.md between <!-- bench:start --> and
  <!-- bench:end --> with the chart and the full tables.

Run it after the runtimes change, then commit the SVG and README together.
"""
import argparse
import datetime
import json
import re
import sys
from html import escape
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from report import fmt_bytes, load  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CASES = ROOT / "bench" / "cases"

# Display order in the tables, names and bar colours (chosen to read on the dark card, and to
# stay apart for common colour blindness; every bar also carries its runtime's name).
RUNTIMES = {
    "cpp": ("C++", "#60a5fa"),
    "rust": ("Rust", "#fb923c"),
    "csharp": ("C#", "#c084fc"),
    "js": ("JavaScript", "#facc15"),
    "python": ("Python", "#2dd4bf"),
    "micro": ("micro-jet", "#f472b6"),
}

# Colours shared with docs/assets/banner.svg.
BG, PANEL, BORDER, TEXT, MUTED, FAINT, ACCENT = "#0b1120", "#111a2e", "#1f2a44", "#e2e8f0", "#94a3b8", "#64748b", "#22c55e"
SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, 'SF Mono', Menlo, Consolas, monospace"

START, END = "<!-- bench:start -->", "<!-- bench:end -->"


def cases():
    """Case name -> (size, description), in the order small, medium, heavy."""
    out = {}
    for f in CASES.glob("*.json"):
        case = json.loads(f.read_text())
        size, _, text = case.get("description", "").partition(": ")
        out[case["name"]] = (size, text) if text else ("", size)
    order = {"Small": 0, "Medium": 1, "Heavy": 2}
    return dict(sorted(out.items(), key=lambda kv: (order.get(kv[1][0], 3), kv[0])))


def by_case(rows, phase):
    """case -> runtime -> row, for one phase."""
    table = {}
    for r in rows:
        if r["phase"] == phase and r["runtime"] in RUNTIMES:
            table.setdefault(r["case"], {})[r["runtime"]] = r
    return table


def fmt_time(ns):
    """Like report.fmt_time, but keeps trailing zeros so the column lines up (1.70 µs, not 1.7 µs)."""
    for unit, size in (("s", 1e9), ("ms", 1e6), ("µs", 1e3), ("ns", 1)):
        if ns >= size or unit == "ns":
            return f"{ns / size:#.3g}".rstrip(".") + f" {unit}"


def ratio(ns, fastest):
    x = ns / fastest
    return f"{x:.1f}×" if x < 10 else f"{x:.0f}×"


def wrap(text, width):
    lines, line = [], ""
    for word in text.split():
        if line and len(line) + 1 + len(word) > width:
            lines.append(line)
            line = word
        else:
            line = f"{line} {word}".strip()
    return lines + [line] if line else lines


def svg(evaluate, info, subtitle):
    """A dark card with one panel per case, two panels to a row."""
    width, pad, gap = 960, 32, 16
    cols = 2
    panel_w = (width - 2 * pad - gap) // cols
    row_h, bar_h = 30, 18
    label_w, value_w = 96, 118
    names = [c for c in info if c in evaluate] + sorted(c for c in evaluate if c not in info)
    most = max((len(evaluate[c]) for c in names), default=0)
    head_h = 92
    panel_h = head_h + most * row_h + 14
    top = 104
    rows_of_panels = (len(names) + cols - 1) // cols
    height = top + rows_of_panels * (panel_h + gap) - gap + 52

    summary = []
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img" aria-labelledby="t d">',
        "<title id=\"t\">Jet benchmarks: evaluate time per runtime</title>",
        None,  # <desc>, filled in below
        f'<rect width="{width}" height="{height}" rx="16" fill="{BG}"/>',
        f'<text x="{pad}" y="50" fill="{TEXT}" font-family="{SANS}" font-size="24" font-weight="700">Evaluate time per run</text>',
        f'<text x="{pad}" y="76" fill="{MUTED}" font-family="{SANS}" font-size="14">{escape(subtitle)}</text>',
        f'<text x="{width - pad}" y="50" fill="{ACCENT}" font-family="{SANS}" font-size="13" font-weight="600" text-anchor="end">lower is better ↓</text>',
    ]
    for i, name in enumerate(names):
        x = pad + (i % cols) * (panel_w + gap)
        y = top + (i // cols) * (panel_h + gap)
        size, text = info.get(name, ("", ""))
        results = sorted(evaluate[name].items(), key=lambda kv: kv[1]["ns"])
        fastest, slowest = results[0][1]["ns"], results[-1][1]["ns"]
        out.append(f'<rect x="{x}" y="{y}" width="{panel_w}" height="{panel_h}" rx="12" fill="{PANEL}" stroke="{BORDER}"/>')
        out.append(f'<text x="{x + 20}" y="{y + 30}" fill="{TEXT}" font-family="{MONO}" font-size="16" font-weight="700">{escape(name)}</text>')
        if size:
            tw = 9 * len(name) + 30
            pw = 7 * len(size) + 16
            out.append(f'<rect x="{x + 20 + tw - 10}" y="{y + 16}" width="{pw}" height="19" rx="9.5" fill="none" stroke="{BORDER}"/>')
            out.append(f'<text x="{x + 20 + tw - 10 + pw / 2}" y="{y + 29.5}" fill="{MUTED}" font-family="{SANS}" font-size="11" font-weight="600" text-anchor="middle" letter-spacing="0.6">{escape(size.upper())}</text>')
        for j, line in enumerate(wrap(text, 62)[:2]):
            out.append(f'<text x="{x + 20}" y="{y + 52 + j * 16}" fill="{FAINT}" font-family="{SANS}" font-size="12.5">{escape(line)}</text>')
        bar_x = x + 20 + label_w
        bar_max = panel_w - 40 - label_w - value_w
        parts = []
        for k, (runtime, r) in enumerate(results):
            label, colour = RUNTIMES[runtime]
            ry = y + head_h + k * row_h
            w = max(3, bar_max * r["ns"] / slowest)
            first = k == 0
            out.append(f'<text x="{x + 20}" y="{ry + 13.5}" fill="{TEXT if first else MUTED}" font-family="{SANS}" font-size="13" font-weight="{600 if first else 400}">{label}</text>')
            out.append(f'<rect x="{bar_x}" y="{ry}" width="{w:.1f}" height="{bar_h}" rx="4" fill="{colour}" fill-opacity="{1 if first else 0.8}"/>')
            vx = x + panel_w - 20
            out.append(f'<text x="{vx - 52}" y="{ry + 13.5}" fill="{TEXT}" font-family="{MONO}" font-size="13" text-anchor="end">{escape(fmt_time(r["ns"]))}</text>')
            if first:
                out.append(f'<text x="{vx}" y="{ry + 13.5}" fill="{ACCENT}" font-family="{SANS}" font-size="12" font-weight="600" text-anchor="end">fastest</text>')
            else:
                out.append(f'<text x="{vx}" y="{ry + 13.5}" fill="{MUTED}" font-family="{MONO}" font-size="12.5" text-anchor="end">{ratio(r["ns"], fastest)}</text>')
            parts.append(f"{label} {fmt_time(r['ns'])}")
        summary.append(f"{name}: " + ", ".join(parts) + ".")
    out.append(f'<text x="{pad}" y="{height - 22}" fill="{FAINT}" font-family="{SANS}" font-size="12">Median of repeated runs on inputs that are already parsed. Cases and harnesses: bench/ in the Jet repository.</text>')
    out.append("</svg>")
    out[2] = f'<desc id="d">{escape(subtitle)}. Fastest first. ' + escape(" ".join(summary)) + "</desc>"
    return "\n".join(out) + "\n"


def table(phase_rows, info, cell):
    present = [rt for rt in RUNTIMES if any(rt in v for v in phase_rows.values())]
    lines = ["| Case | " + " | ".join(RUNTIMES[rt][0] for rt in present) + " |", "|---|" + "---:|" * len(present)]
    for name in [c for c in info if c in phase_rows] + sorted(c for c in phase_rows if c not in info):
        results = phase_rows[name]
        fastest = min(r["ns"] for r in results.values())
        cells = []
        for rt in present:
            r = results.get(rt)
            cells.append(cell(r, r is not None and r["ns"] == fastest) if r else "")
        lines.append(f"| `{name}` | " + " | ".join(cells) + " |")
    return "\n".join(lines)


def time_cell(r, fastest):
    t = fmt_time(r["ns"])
    return f"**{t}**" if fastest else t


def memory_cell(r, _):
    bits = []
    if "peak_bytes" in r:
        bits.append(f"{fmt_bytes(r['peak_bytes'])} peak")
    elif "bytes" in r:
        bits.append(f"{fmt_bytes(r['bytes'])} allocated")
    if "allocs" in r:
        bits.append(f"{r['allocs']:,.0f} allocs")
    return " · ".join(bits)


def section(rows, svg_path, subtitle):
    info = cases()
    evaluate, load_ = by_case(rows, "evaluate"), by_case(rows, "load")
    memory = {c: {rt: r for rt, r in v.items() if "peak_bytes" in r or "bytes" in r} for c, v in evaluate.items()}
    memory = {c: v for c, v in memory.items() if v}
    rel = svg_path.resolve().relative_to(ROOT).as_posix()
    parts = [
        START,
        "<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->",
        "",
        f'<img src="{rel}" alt="Bar chart of evaluate time per runtime for each benchmark case. The numbers are in the tables below." width="100%">',
        "",
        "<details>",
        "<summary><b>All numbers</b>: evaluate, load and memory</summary>",
        "",
        f"{subtitle}. Fastest in **bold**.",
        "",
        "**Evaluate**: run a loaded rule on parsed inputs (the hot path)."
        + (" micro-jet has no JSON document type, so its inputs are already set on a run"
           " ([what is measured](bench/README.md#what-is-measured))." if "micro" in {r["runtime"] for r in rows} else ""),
        "",
        table(evaluate, info, time_cell),
        "",
        "**Load**: parse the rule's JSON text and type check it.",
        "",
        table(load_, info, time_cell),
    ]
    if memory:
        parts += ["", "**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc;"
                  " micro-jet never allocates, and its peak is the smallest arena that works).", "", table(memory, info, memory_cell)]
    parts += ["", "</details>", "", END]
    return "\n".join(parts)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", nargs="+", help="result files or directories from bench/run.sh")
    ap.add_argument("--machine", default="a 4-core cloud container", help="what the numbers were measured on")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    ap.add_argument("--readme", type=Path, default=ROOT / "README.md")
    ap.add_argument("--svg", type=Path, default=ROOT / "docs" / "assets" / "benchmarks.svg")
    a = ap.parse_args()

    rows = load(a.results)
    if not rows:
        sys.exit("no benchmark results found")
    subtitle = f"Median time per run on {a.machine}, {a.date}"
    a.svg.write_text(svg(by_case(rows, "evaluate"), cases(), subtitle))

    readme = a.readme.read_text()
    block = re.compile(re.escape(START) + ".*?" + re.escape(END), re.S)
    if not block.search(readme):
        sys.exit(f"{a.readme}: add {START} and {END} where the overview should go")
    a.readme.write_text(block.sub(lambda _: section(rows, a.svg, subtitle), readme))
    print(f"wrote {a.svg.relative_to(ROOT)} and updated {a.readme.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
