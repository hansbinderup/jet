#!/usr/bin/env python3
"""Draws the README's statistics card: runtimes, conformance tests, coverage and fuzzing.

    python3 scripts/stats-card.py --coverage coverage.json --fuzz fuzz.json --out _site/stats

Reads what scripts/coverage.py and scripts/fuzz-totals.py write, and counts the tests in
conformance/cases. Writes card.svg, four figures in a row, and card-narrow.svg, two by two, which
the README shows on phones.
"""
import argparse
import json
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# The colours and fonts of docs/assets/banner.svg and the benchmark charts.
BG, BORDER, TEXT, MUTED, FAINT = "#0b1120", "#1f2a44", "#f1f5f9", "#94a3b8", "#7c8aa0"
SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
TILE_W, TILE_H = 240, 136


def short(n):
    for unit, size in ((" billion", 10**9), (" million", 10**6), ("k", 10**3)):
        if n >= size:
            return f"{n // (size // 10) / 10:.1f}{unit}" if n < 10 * size else f"{n // size}{unit}"
    return str(n)


def conformance_tests():
    """Each set of inputs is a test, and so is each rule that has to be rejected."""
    files = [json.loads(f.read_text(encoding="utf-8")) for f in (ROOT / "conformance" / "cases").glob("*.json")]
    return sum(len(f.get("cases", [None])) for f in files)


def card(figures, columns):
    rows = -(-len(figures) // columns)
    width, height = columns * TILE_W, rows * TILE_H
    text = ". ".join(f"{value} {label}, {note}" for value, label, note in figures)
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img" aria-labelledby="t d">',
        '<title id="t">Jet in numbers</title>',
        f'<desc id="d">{escape(text)}.</desc>',
        f'<rect width="{width}" height="{height}" rx="12" fill="{BG}"/>',
    ]
    for c in range(1, columns):
        out.append(f'<path d="M{c * TILE_W} 24V{height - 24}" stroke="{BORDER}"/>')
    for r in range(1, rows):
        out.append(f'<path d="M24 {r * TILE_H}H{width - 24}" stroke="{BORDER}"/>')
    for i, (value, label, note) in enumerate(figures):
        x, y = i % columns * TILE_W + 24, i // columns * TILE_H
        out.append(f'<g font-family="{SANS}">')
        out.append(f'<text x="{x}" y="{y + 58}" fill="{TEXT}" font-size="34" font-weight="700" letter-spacing="-0.5">{escape(value)}</text>')
        out.append(f'<text x="{x}" y="{y + 86}" fill="{MUTED}" font-size="17" font-weight="600">{escape(label)}</text>')
        out.append(f'<text x="{x}" y="{y + 109}" fill="{FAINT}" font-size="15">{escape(note)}</text>')
        out.append("</g>")
    return "\n".join([*out, "</svg>"]) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--coverage", type=Path, required=True, help="written by scripts/coverage.py --out")
    ap.add_argument("--fuzz", type=Path, required=True, help="written by scripts/fuzz-totals.py --out")
    ap.add_argument("--out", type=Path, required=True, help="directory to write the cards to")
    a = ap.parse_args()

    coverage = json.loads(a.coverage.read_text())
    lines = coverage["total"]
    fuzz = json.loads(a.fuzz.read_text())["total"]
    figures = [
        (str(len(coverage["runtimes"])), "runtimes", "one rule, one answer"),
        (str(conformance_tests()), "conformance tests", "shared by every runtime"),
        # Rounded down, like scripts/coverage.py, so 100% means every line.
        (f"{lines['covered'] * 1000 // lines['lines'] / 10:.1f}%", "line coverage", "across all runtimes"),
        (short(fuzz["inputs"]), "inputs fuzzed", f"in {fuzz['seconds'] // 3600:,} hours of CI"),
    ]
    a.out.mkdir(parents=True, exist_ok=True)
    for name, columns in (("card.svg", 4), ("card-narrow.svg", 2)):
        (a.out / name).write_text(card(figures, columns), encoding="utf-8")


if __name__ == "__main__":
    main()
