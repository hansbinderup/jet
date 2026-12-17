#!/usr/bin/env python3
"""Universal Jet runtime generator (internal tooling; users only see its output).

    python3 generator/generate.py               generate every language pack into dist/
    python3 generator/generate.py cpp js        generate selected packs
    python3 generator/generate.py --out DIR     write somewhere else

Reads spec/jet.spec.json (what the language means) and langs/<lang>/pack.json
(how one language expresses it), fills the @@SLOTS@@ in the pack's core
template and writes the finished runtime. Nothing here is specific to any
target language. Standard library only.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

import resolve

ROOT = Path(__file__).resolve().parent.parent
PARAM_KINDS = ("bool", "int", "double", "string")


class GenError(Exception):
    pass


@dataclass
class Row:
    index: int
    kind: str  # binary | unary | index | method
    token: str
    prec: int
    lazy: bool
    nonassoc: bool
    op: dict


def rows(spec: dict) -> list[Row]:
    """Flatten the spec into one row per overload, in a fixed order shared by every runtime."""
    out: list[Row] = []

    def push(kind, token, op, prec=0, lazy=False, nonassoc=False):
        out.append(Row(len(out), kind, token, prec, lazy, nonassoc, op))

    for b in spec["binary"]:
        for o in b["overloads"]:
            push("binary", b["token"], o, b["prec"], bool(b.get("lazy")), b.get("assoc") == "none")
    for u in spec["unary"]:
        for o in u["overloads"]:
            push("unary", u["token"], o)
    for o in spec["index"]["overloads"]:
        push("index", "[]", o)
    for m in spec["methods"]:
        for o in m["overloads"]:
            push("method", m["name"], o)

    seen: set[str] = set()
    for r in out:
        if r.op["id"] in seen:
            raise GenError(f"spec: duplicate overload id '{r.op['id']}'")
        seen.add(r.op["id"])
    return out


def params(sig: str) -> list[str]:
    """'list<T>, fn<T, U> -> list<U>' -> ['list<T>', 'fn<T, U>']"""
    arrow = sig.rfind("->")
    if arrow < 0:
        raise GenError(f"spec: signature '{sig}' has no '->'")
    out, depth, cur = [], 0, ""
    for c in sig[:arrow]:
        depth += c == "<"
        depth -= c == ">"
        if c == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def param_kind(t: str) -> str:
    if t.startswith("fn<"):
        return "fn"
    if t.startswith("list<"):
        return "list"
    if t in PARAM_KINDS:
        return t
    if re.fullmatch(r"[A-Z]", t):
        return "any"
    raise GenError(f"spec: unsupported parameter type '{t}'")


def fill(template: str, **fields) -> str:
    """Replace {name} placeholders; '{{' and '}}' are literal braces."""

    def sub(m: re.Match) -> str:
        tok = m.group(0)
        if tok == "{{":
            return "{"
        if tok == "}}":
            return "}"
        key = m.group(1)
        if key not in fields:
            raise GenError(f"template field '{{{key}}}' is not available here")
        v = fields[key]
        return ("true" if v else "false") if isinstance(v, bool) else str(v)

    return re.sub(r"\{\{|\}\}|\{([A-Za-z0-9_]+)\}", sub, template)


def string_literal(s: str) -> str:
    # JSON string syntax is valid in C++, JS, C#, Java, ... for the ASCII tokens we emit.
    return json.dumps(s)


def generate(spec: dict, pack: dict, pack_dir: Path, lang: str) -> str:
    all_rows = rows(spec)
    impl: dict = pack["impl"]
    fmt: dict = pack["formats"]

    missing = [r.op["id"] for r in all_rows if r.op["id"] not in impl]
    if missing:
        raise GenError(f"langs/{lang}: no implementation for {', '.join(missing)}")
    ids = {r.op["id"] for r in all_rows}
    unknown = [k for k in impl if k not in ids]
    if unknown:
        raise GenError(f"langs/{lang}: implementation for unknown overload {', '.join(unknown)}")

    try:
        table = resolve.build(all_rows)
    except resolve.ResolveError as e:
        raise GenError(str(e)) from e
    ids_by_index = {r.index: r.op["id"] for r in all_rows}
    resolve_rows = fmt.get("resolve_sep", "\n").join(
        fill(fmt["resolve"], key=string_literal(e.key), op=e.op, id=ids_by_index[e.op],
             rule=string_literal(e.rule), fnret=string_literal(e.fnret))
        for e in table
    )

    binary, seen_binary = [], set()
    for b in spec["binary"]:
        if b["token"] in seen_binary:
            raise GenError(f"spec: binary operator '{b['token']}' listed twice")
        seen_binary.add(b["token"])
        binary.append(fill(fmt["binary"], token=string_literal(b["token"]), prec=b["prec"], nonassoc=b.get("assoc") == "none"))
    unary = [fill(fmt["unary"], token=string_literal(u["token"])) for u in spec["unary"]]
    methods = [fill(fmt["method"], name=string_literal(m["name"])) for m in spec["methods"]]

    cases = []
    for r in all_rows:
        ps = params(r.op["sig"])
        binds, args = [], []
        for i, p in enumerate(ps):
            kind = param_kind(p)
            if kind == "fn":
                args.append(fill(fmt["arg_lambda"], i=i))
                continue
            if r.lazy and i > 0:
                ref = fill(fmt["arg_lazy"], i=i)
            else:
                binds.append(fill(fmt["arg_bind"], i=i))
                ref = fill(fmt["arg_ref"], i=i)
            args.append(pack["extract"][kind].replace("{v}", ref))

        def arg(m: re.Match, r=r, args=args) -> str:
            n = int(m.group(1))
            if n >= len(args):
                raise GenError(f"langs/{lang}: '{r.op['id']}' uses {{{n}}} but has {len(args)} parameters")
            return args[n]

        result = re.sub(r"\{(\d+)\}", arg, impl[r.op["id"]])
        cases.append(fill(fmt["eval_case"], index=r.index, id=r.op["id"], bind=" ".join(binds), result=result))

    c = pack["comment"]
    slots = {
        "NOTICE": f"{c} GENERATED from spec/jet.spec.json and langs/{lang}/ by generator/generate.py. Do not edit.",
        "VERSION": string_literal(spec["version"]),
        "KEYWORDS": ", ".join(string_literal(k) for k in spec["keywords"]),
        "BINARY": fmt.get("binary_sep", "\n").join(binary),
        "UNARY": fmt.get("unary_sep", ", ").join(unary),
        "METHODS": fmt.get("method_sep", ", ").join(methods),
        "RESOLVE": resolve_rows,
        "RESOLVE_COUNT": str(len(table)),
        "EVAL_CASES": "\n".join(cases),
    }
    template = (pack_dir / pack["template"]).read_text(encoding="utf-8")

    def slot(m: re.Match) -> str:
        name = m.group(1)
        if name not in slots:
            raise GenError(f"langs/{lang}/{pack['template']}: unknown slot @@{name}@@")
        return slots[name]

    return re.sub(r"@@([A-Z_]+)@@", slot, template)


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("langs", nargs="*", help="language packs to generate (default: all)")
    ap.add_argument("--out", type=Path, default=ROOT / "dist", help="output directory (default: dist/)")
    args = ap.parse_args(argv)

    spec = json.loads((ROOT / "spec" / "jet.spec.json").read_text(encoding="utf-8"))
    packs = sorted(p.parent.name for p in (ROOT / "langs").glob("*/pack.json"))
    for lang in args.langs:
        if lang not in packs:
            print(f"unknown language pack '{lang}' (have: {', '.join(packs)})", file=sys.stderr)
            return 2
    try:
        for lang in args.langs or packs:
            pack_dir = ROOT / "langs" / lang
            pack = json.loads((pack_dir / "pack.json").read_text(encoding="utf-8"))
            out = args.out / pack["output"]
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(generate(spec, pack, pack_dir, lang), encoding="utf-8")
            print(f"{lang}: wrote {out.relative_to(ROOT) if out.is_relative_to(ROOT) else out}")
    except GenError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
