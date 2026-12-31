#!/usr/bin/env python3
"""Draws the benchmark overviews for the docs and the main README from a benchmark run.

  python3 bench/readme.py build/bench --machine "a 4-core cloud container"

Reads the result files that bench/run.sh writes (see report.py). The
Performance page (docs/guide/performance.md) has two overviews, because the
Jet runtimes and micro-jet run the same rules for different jobs:

- the Jet runtimes (C++, Rust, C#, Kotlin, Swift, Dart, JavaScript, Python): writes
  docs/assets/benchmarks.svg, evaluate time per case, one bar per runtime,
  fastest first, each bar labelled with its runtime, time and how many times
  slower than the fastest it is, and replaces the part of the page between
  <!-- bench:start --> and <!-- bench:end --> with the chart and the tables;
- micro-jet: writes docs/assets/benchmarks-micro.svg, its time and memory per
  case, and replaces the part between <!-- bench-micro:start --> and
  <!-- bench-micro:end --> with the chart and a table.

The main README shows only the first chart, from the same SVG.

Run it after the runtimes change, then commit the SVGs and the page together.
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

# The Jet runtimes: display order in the tables, names and bar colours (chosen to read on the
# dark card, and to stay apart for common colour blindness; every bar also carries its runtime's name).
RUNTIMES = {
    "cpp": ("C++", "#60a5fa"),
    "rust": ("Rust", "#fb923c"),
    "csharp": ("C#", "#c084fc"),
    "kotlin": ("Kotlin", "#a3e635"),
    "swift": ("Swift", "#f87171"),
    "dart": ("Dart", "#94a3b8"),
    "js": ("JavaScript", "#facc15"),
    "python": ("Python", "#2dd4bf"),
}
MICRO, MICRO_COLOUR = "micro", "#f472b6"

# Colours shared with docs/assets/banner.svg.
# FAINT is lighter than the banner's so that small text keeps 4.5:1 contrast on the panels.
BG, PANEL, BORDER, TEXT, MUTED, FAINT, ACCENT = "#0b1120", "#111a2e", "#1f2a44", "#e2e8f0", "#94a3b8", "#7c8aa0", "#22c55e"
SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, 'SF Mono', Menlo, Consolas, monospace"

START, END = "<!-- bench:start -->", "<!-- bench:end -->"
MICRO_START, MICRO_END = "<!-- bench-micro:start -->", "<!-- bench-micro:end -->"


def cases():
    """Case name -> (size, description), in the order small, medium, heavy."""
    out = {}
    for f in CASES.glob("*.json"):
        case = json.loads(f.read_text())
        size, _, text = case.get("description", "").partition(": ")
        out[case["name"]] = (size, text) if text else ("", size)
    order = {"Small": 0, "Medium": 1, "Heavy": 2}
    return dict(sorted(out.items(), key=lambda kv: (order.get(kv[1][0], 3), kv[0])))


def by_case(rows, phase, runtimes=RUNTIMES):
    """case -> runtime -> row, for one phase."""
    table = {}
    for r in rows:
        if r["phase"] == phase and r["runtime"] in runtimes:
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


def ordered(info, by_case_rows):
    """Case names in the order of bench/cases, then any others."""
    return [c for c in info if c in by_case_rows] + sorted(c for c in by_case_rows if c not in info)


def panel_head(out, x, y, panel_w, panel_h, name, info):
    """A case's panel: its card, name, size and description."""
    size, text = info.get(name, ("", ""))
    out.append(f'<rect x="{x}" y="{y}" width="{panel_w}" height="{panel_h}" rx="12" fill="{PANEL}" stroke="{BORDER}"/>')
    out.append(f'<text x="{x + 20}" y="{y + 30}" fill="{TEXT}" font-family="{MONO}" font-size="16" font-weight="700">{escape(name)}</text>')
    if size:
        tw = 9 * len(name) + 30
        pw = 7 * len(size) + 16
        out.append(f'<rect x="{x + 20 + tw - 10}" y="{y + 16}" width="{pw}" height="19" rx="9.5" fill="none" stroke="{BORDER}"/>')
        out.append(f'<text x="{x + 20 + tw - 10 + pw / 2}" y="{y + 29.5}" fill="{MUTED}" font-family="{SANS}" font-size="11" font-weight="600" text-anchor="middle" letter-spacing="0.6">{escape(size.upper())}</text>')
    for j, line in enumerate(wrap(text, 62)[:2]):
        out.append(f'<text x="{x + 20}" y="{y + 52 + j * 16}" fill="{FAINT}" font-family="{SANS}" font-size="12.5">{escape(line)}</text>')


def card(width, height, title, subtitle, badge, desc_title, ids):
    # ids: a prefix of its own per chart, since the docs site inlines both in one page.
    return [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img" aria-labelledby="{ids}-t {ids}-d">',
        f"<title id=\"{ids}-t\">{escape(desc_title)}</title>",
        None,  # <desc>, filled in by the caller
        f'<rect width="{width}" height="{height}" rx="16" fill="{BG}"/>',
        f'<text x="32" y="50" fill="{TEXT}" font-family="{SANS}" font-size="24" font-weight="700">{escape(title)}</text>',
        f'<text x="32" y="76" fill="{MUTED}" font-family="{SANS}" font-size="14">{escape(subtitle)}</text>',
        f'<text x="{width - 32}" y="50" fill="{ACCENT}" font-family="{SANS}" font-size="13" font-weight="600" text-anchor="end">{escape(badge)}</text>',
    ]


def svg(evaluate, info, subtitle):
    """The Jet runtimes: a dark card with one panel per case, two panels to a row."""
    width, pad, gap = 960, 32, 16
    cols = 2
    panel_w = (width - 2 * pad - gap) // cols
    row_h, bar_h = 30, 18
    label_w, value_w = 96, 118
    names = ordered(info, evaluate)
    most = max((len(evaluate[c]) for c in names), default=0)
    head_h = 92
    panel_h = head_h + most * row_h + 14
    top = 104
    rows_of_panels = (len(names) + cols - 1) // cols
    height = top + rows_of_panels * (panel_h + gap) - gap + 52

    summary = []
    out = card(width, height, "Evaluate time per run", subtitle, "lower is better ↓", "Jet benchmarks: evaluate time per runtime", "bench")
    for i, name in enumerate(names):
        x = pad + (i % cols) * (panel_w + gap)
        y = top + (i // cols) * (panel_h + gap)
        results = sorted(evaluate[name].items(), key=lambda kv: kv[1]["ns"])
        fastest, slowest = results[0][1]["ns"], results[-1][1]["ns"]
        panel_head(out, x, y, panel_w, panel_h, name, info)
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
    out[2] = f'<desc id="bench-d">{escape(subtitle)}. Fastest first. ' + escape(" ".join(summary)) + "</desc>"
    return "\n".join(out) + "\n"


def micro_svg(rows, info, subtitle):
    """micro-jet: a dark card with one panel per case, two panels to a row. Each panel has a row
    of three figures for a run (evaluate, JSON round, arena) and, when the run has bytecode, a
    row of two for loading the rule (from JSON, and from bytecode)."""
    width, pad, gap = 960, 32, 16
    cols = 2
    panel_w = (width - 2 * pad - gap) // cols
    head_h, tile_h, tile_gap = 92, 64, 8
    phases = {p: by_case(rows, p, {MICRO: None}) for p in ("evaluate", "json", "load", "bytecode")}
    two_rows = bool(phases["bytecode"])
    panel_h = head_h + tile_h * (2 if two_rows else 1) + (tile_gap if two_rows else 0) + 20
    top = 104
    names = ordered(info, phases["evaluate"])
    rows_of_panels = (len(names) + cols - 1) // cols
    height = top + rows_of_panels * (panel_h + gap) - gap + 68

    def get(phase, name):
        return phases[phase].get(name, {}).get(MICRO)

    def tile(tx, ty, tw, label, value, strong, note=None):
        out.append(f'<rect x="{tx:.1f}" y="{ty}" width="{tw:.1f}" height="{tile_h}" rx="8" fill="{BG}" stroke="{BORDER}"/>')
        out.append(f'<rect x="{tx:.1f}" y="{ty}" width="3" height="{tile_h}" rx="1.5" fill="{MICRO_COLOUR}" fill-opacity="{1 if strong else 0.6}"/>')
        out.append(f'<text x="{tx + 13:.1f}" y="{ty + 22}" fill="{MUTED}" font-family="{SANS}" font-size="10.5" font-weight="600" letter-spacing="0.6">{label}</text>')
        out.append(f'<text x="{tx + 13:.1f}" y="{ty + 47}" fill="{TEXT}" font-family="{MONO}" font-size="15.5" font-weight="{700 if strong else 400}">{escape(value)}</text>')
        if note:
            out.append(f'<text x="{tx + tw - 12:.1f}" y="{ty + 47}" fill="{ACCENT}" font-family="{SANS}" font-size="12" font-weight="600" text-anchor="end">{escape(note)}</text>')

    out = card(width, height, "micro-jet: time and memory per run", subtitle, "0 allocations", "micro-jet benchmarks: time and memory per case", "bench-micro")
    summary = []
    inner = panel_w - 40
    for i, name in enumerate(names):
        x = pad + (i % cols) * (panel_w + gap)
        y = top + (i // cols) * (panel_h + gap)
        panel_head(out, x, y, panel_w, panel_h, name, info)
        evaluate = get("evaluate", name)
        json_round, load_, bytecode = get("json", name), get("load", name), get("bytecode", name)
        run_tiles = [
            ("EVALUATE", fmt_time(evaluate["ns"])),
            ("JSON ROUND", fmt_time(json_round["ns"]) if json_round else "–"),
            ("ARENA", fmt_bytes(evaluate["peak_bytes"]) if "peak_bytes" in evaluate else "–"),
        ]
        tw = (inner - 2 * tile_gap) / 3
        for k, (label, value) in enumerate(run_tiles):
            tile(x + 20 + k * (tw + tile_gap), y + head_h, tw, label, value, k == 0)
        parts = [f"{label.lower()} {value}" for label, value in run_tiles]
        if two_rows:
            tw = (inner - tile_gap) / 2
            ty = y + head_h + tile_h + tile_gap
            tile(x + 20, ty, tw, "LOAD FROM JSON", fmt_time(load_["ns"]) if load_ else "–", False)
            faster = ratio(load_["ns"], bytecode["ns"]) + " faster" if load_ and bytecode else None
            tile(x + 20 + tw + tile_gap, ty, tw, "LOAD FROM BYTECODE", fmt_time(bytecode["ns"]) if bytecode else "–", False, faster)
            parts += [f"load from JSON {fmt_time(load_['ns']) if load_ else '–'}", f"load from bytecode {fmt_time(bytecode['ns']) if bytecode else '–'}"]
        elif load_:
            parts.append(f"load {fmt_time(load_['ns'])}")
        summary.append(f"{name}: " + ", ".join(parts) + ".")
    notes = [
        "Evaluate: a run whose inputs are already set. JSON round: read the inputs from JSON text, evaluate, write the outputs.",
        "Arena: the smallest buffer a run works in; micro-jet never calls malloc. Load: parse and type check the rule, or load its bytecode.",
    ]
    for j, line in enumerate(notes):
        out.append(f'<text x="{pad}" y="{height - 40 + j * 18}" fill="{FAINT}" font-family="{SANS}" font-size="12">{escape(line)}</text>')
    out.append("</svg>")
    out[2] = f'<desc id="bench-micro-d">{escape(subtitle)}. ' + escape(" ".join(summary)) + "</desc>"
    return "\n".join(out) + "\n"


def table(phase_rows, info, cell):
    present = [rt for rt in RUNTIMES if any(rt in v for v in phase_rows.values())]
    lines = ["| Case | " + " | ".join(RUNTIMES[rt][0] for rt in present) + " |", "|---|" + "---:|" * len(present)]
    for name in ordered(info, phase_rows):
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


def img(svg_path, alt):
    # The page is in docs/guide. Markdown rather than <img>, since the docs site inlines it.
    rel = svg_path.resolve().relative_to(ROOT / "docs").as_posix()
    return f"![{alt}](../{rel})"


def section(rows, svg_path, subtitle):
    """The Jet runtimes: chart, then evaluate, load and memory tables."""
    info = cases()
    evaluate, load_ = by_case(rows, "evaluate"), by_case(rows, "load")
    memory = {c: {rt: r for rt, r in v.items() if "peak_bytes" in r or "bytes" in r} for c, v in evaluate.items()}
    memory = {c: v for c, v in memory.items() if v}
    parts = [
        START,
        "<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->",
        "",
        img(svg_path, "Bar chart of evaluate time per Jet runtime for each benchmark case. The numbers are in the tables below."),
        "",
        f"{subtitle}. Fastest in **bold**.",
        "",
        "**Evaluate**: run a loaded rule on parsed inputs (the hot path).",
        "",
        table(evaluate, info, time_cell),
        "",
        "**Load**: parse the rule's JSON text and type check it.",
        "",
        table(load_, info, time_cell),
    ]
    if memory:
        parts += ["", "**Memory** per evaluate run, where the runtime can count it exactly (Python's peak is from tracemalloc).",
                  "", table(memory, info, memory_cell)]
    parts += ["", END]
    return "\n".join(parts)


def micro_section(rows, svg_path, subtitle):
    """micro-jet: chart, then one table of its phases and buffers."""
    info = cases()
    phases = {p: by_case(rows, p, {MICRO: None}) for p in ("evaluate", "json", "load", "bytecode")}
    has_bytecode = bool(phases["bytecode"])

    def cell(phase, name, show):
        r = phases[phase].get(name, {}).get(MICRO)
        return show(r) if r else ""

    def peak(r):
        return fmt_bytes(r["peak_bytes"]) if "peak_bytes" in r else ""

    head = ["Case", "Evaluate", "JSON round", "Load", "Arena per run", "Load buffer"]
    if has_bytecode:
        head = ["Case", "Evaluate", "JSON round", "Load from JSON", "Load from bytecode", "Arena per run", "Load buffer", "Bytecode load buffer"]
    lines = ["| " + " | ".join(head) + " |", "|---|" + "---:|" * (len(head) - 1)]
    for name in ordered(info, phases["evaluate"]):
        cells = [
            cell("evaluate", name, lambda r: fmt_time(r["ns"])),
            cell("json", name, lambda r: fmt_time(r["ns"])),
            cell("load", name, lambda r: fmt_time(r["ns"])),
        ]
        if has_bytecode:
            cells.append(cell("bytecode", name, lambda r: fmt_time(r["ns"])))
        cells += [cell("evaluate", name, peak), cell("load", name, peak)]
        if has_bytecode:
            cells.append(cell("bytecode", name, peak))
        lines.append(f"| `{name}` | " + " | ".join(cells) + " |")
    return "\n".join([
        MICRO_START,
        "<!-- Generated by bench/readme.py from a benchmark run. Don't edit by hand. -->",
        "",
        img(svg_path, "micro-jet's evaluate, JSON round and load time (from JSON and from bytecode), and the arena a run needs, for each benchmark case. The numbers are in the table below."),
        "",
        f"{subtitle}.",
        "",
        "**Evaluate**: a run whose inputs are already set (micro-jet has no JSON document type;"
        " [what is measured](../../bench/README.md#what-is-measured)). **JSON round**: start a run, read the inputs"
        " from JSON text, evaluate and write the outputs as JSON. **Load**: parse the rule's JSON text and type"
        " check it" + (", or load the same rule as [bytecode](../languages/bytecode.md) compiled ahead of time"
                       if has_bytecode else "") + ". **Arena per run** and **load buffer**: the smallest buffers that work, found by trying sizes."
        " micro-jet makes no allocations.",
        "",
        "\n".join(lines),
        "",
        MICRO_END,
    ])


def replace(text, start, end, new, path):
    block = re.compile(re.escape(start) + ".*?" + re.escape(end), re.S)
    if not block.search(text):
        sys.exit(f"{path}: add {start} and {end} where the overview should go")
    return block.sub(lambda _: new, text)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", nargs="+", help="result files or directories from bench/run.sh")
    ap.add_argument("--machine", default="a 4-core cloud container", help="what the numbers were measured on")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    ap.add_argument("--page", type=Path, default=ROOT / "docs" / "guide" / "performance.md")
    ap.add_argument("--svg", type=Path, default=ROOT / "docs" / "assets" / "benchmarks.svg")
    ap.add_argument("--micro-svg", type=Path, default=ROOT / "docs" / "assets" / "benchmarks-micro.svg")
    a = ap.parse_args()

    rows = load(a.results)
    if not rows:
        sys.exit("no benchmark results found")
    subtitle = f"Median time per run on {a.machine}, {a.date}"
    page = a.page.read_text()
    wrote = []
    if by_case(rows, "evaluate"):
        a.svg.write_text(svg(by_case(rows, "evaluate"), cases(), subtitle))
        page = replace(page, START, END, section(rows, a.svg, subtitle), a.page)
        wrote.append(a.svg)
    if by_case(rows, "evaluate", {MICRO: None}):
        a.micro_svg.write_text(micro_svg(rows, cases(), subtitle))
        page = replace(page, MICRO_START, MICRO_END, micro_section(rows, a.micro_svg, subtitle), a.page)
        wrote.append(a.micro_svg)
    a.page.write_text(page)
    print("wrote " + " and ".join(str(p) for p in wrote) + f" and updated {a.page}")


if __name__ == "__main__":
    main()
