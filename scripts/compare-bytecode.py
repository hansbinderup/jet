#!/usr/bin/env python3
"""Checks that two runtimes compiled the conformance suite to the same micro-jet bytecode.

    python3 scripts/compare-bytecode.py DIR_A DIR_B [--ignore-source-hash]

Both directories must hold the same .jetb files with the same bytes. --ignore-source-hash skips
the source hash (bytes 12 to 19) and the CRC-32 at the end, which covers it: use it when the two
runners hash differently written JSON text of the same programs.
"""
import sys
from pathlib import Path


def main(argv):
    ignore = "--ignore-source-hash" in argv
    a, b = (Path(x) for x in argv if x != "--ignore-source-hash")
    names_a, names_b = {p.name for p in a.glob("*.jetb")}, {p.name for p in b.glob("*.jetb")}
    problems = [f"only in {a}: {n}" for n in sorted(names_a - names_b)] + [f"only in {b}: {n}" for n in sorted(names_b - names_a)]
    for name in sorted(names_a & names_b):
        x, y = (a / name).read_bytes(), (b / name).read_bytes()
        if ignore:
            x, y = x[:12] + x[20:-4], y[:12] + y[20:-4]
        if x != y:
            at = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
            problems.append(f"{name}: differs at byte {at}")
    for p in problems:
        print(p)
    print(f"{len(names_a & names_b)} files compared, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
