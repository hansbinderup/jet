#!/usr/bin/env python3
"""Worst-case call stack of micro-jet's entry points, from an object file built with -fstack-usage.

  python3 scripts/micro-stack.py microjet.o microjet.su [entry ...]

micro-jet doesn't recurse, so the deepest call chain from each entry point has a fixed size: this
walks the call graph (the call relocations in each function's own section, so build with
-ffunction-sections) and adds up the frames from the .su file. Calls into the C library
(snprintf, strtod, ...) and through the app's pointers (host functions, the allocator) are not
counted; the table says which C library functions each chain reaches, so their stack can be
added for a given toolchain. scripts/micro-size.sh prints this for a few microcontrollers.
"""
import re
import subprocess
import sys

DEFAULT_ENTRIES = ["microjet_load_json", "microjet_begin", "microjet_set_inputs_json", "microjet_eval", "microjet_get_outputs_json"]


def frames(su_path):
    out = {}
    for line in open(su_path):
        # file:line:col:name<TAB>bytes<TAB>static|dynamic|bounded
        where, size, kind = line.rstrip("\n").split("\t")
        name = where.rsplit(":", 1)[-1]
        out[name] = (int(size), kind)
    return out


def calls(obj, objdump):
    text = subprocess.run([objdump, "-dr", obj], capture_output=True, text=True, check=True).stdout
    graph, fn = {}, None
    for line in text.splitlines():
        m = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
        if m:
            if m.group(1).startswith((".", "$")):  # a local label inside the function (RISC-V)
                continue
            fn = m.group(1)
            graph.setdefault(fn, set())
            continue
        m = re.search(r"R_\w*(?:CALL|JUMP\d*|PCREL\w*|BRANCH\w*|PLT\w*)\s+(\S+)", line)
        if m and fn:
            callee = m.group(1).split("+")[0]
            if not callee.startswith("."):
                graph[fn].add(callee)
    return graph


def worst(fn, graph, sizes, memo, path=()):
    """(bytes, chain, C library functions reached) of the deepest chain from fn."""
    if fn in memo:
        return memo[fn]
    if fn in path:
        raise SystemExit(f"recursion: {' -> '.join(path + (fn,))}")
    own = sizes.get(fn, (0, ""))[0]
    best, chain, libc = 0, [], set()
    for callee in sorted(graph.get(fn, ())):
        if callee == fn:
            continue
        if callee not in graph:  # not defined here: the C library
            libc.add(callee)
            continue
        b, c, l = worst(callee, graph, sizes, memo, path + (fn,))
        libc |= l
        if b > best:
            best, chain = b, c
    memo[fn] = (own + best, [fn] + chain, libc)
    return memo[fn]


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    obj, su = sys.argv[1], sys.argv[2]
    entries = sys.argv[3:] or DEFAULT_ENTRIES
    objdump = "llvm-objdump"
    for candidate in ("llvm-objdump", "llvm-objdump-18", "llvm-objdump-19", "llvm-objdump-17"):
        if subprocess.run(["sh", "-c", f"command -v {candidate}"], capture_output=True).returncode == 0:
            objdump = candidate
            break
    sizes, graph, memo = frames(su), calls(obj, objdump), {}
    dynamic = [f for f, (_, kind) in sizes.items() if kind != "static"]
    for e in entries:
        b, chain, libc = worst(e, graph, sizes, memo)
        print(f"{e}\t{b}\t{' > '.join(chain)}\t{' '.join(sorted(libc))}")
    if dynamic:
        print("dynamic frames (not exact): " + " ".join(sorted(dynamic)), file=sys.stderr)


if __name__ == "__main__":
    main()
