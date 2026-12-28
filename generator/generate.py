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
PARAM_KINDS = ("bool", "int", "double", "string", "json")


class GenError(Exception):
    pass


@dataclass
class Row:
    index: int
    kind: str  # binary | unary | index | method
    token: str
    prec: int
    lazy: bool | str  # True: right operand delayed; "all": every operand
    nonassoc: bool
    op: dict



SPEC_ROW = re.compile(r"^\| (\d+) \| `([A-Z_]+)` \|.*\|", re.M)


def load_bytecode() -> dict:
    """spec/bytecode.json, checked: no number twice in a group, and SPEC.md lists the same instructions."""
    spec = json.loads((ROOT / "spec/bytecode.json").read_text(encoding="utf-8"))
    for group, members in spec.items():
        if group.startswith("$"):
            continue
        numbers = [m["bit"] if isinstance(m, dict) else m for m in members.values()]
        if len(set(numbers)) != len(numbers):
            raise GenError(f"spec/bytecode.json: a number is used twice in '{group}'")
    documented = {name.lower(): int(n) for n, name in SPEC_ROW.findall((ROOT / "SPEC.md").read_text(encoding="utf-8"))}
    if documented != spec["instructions"]:
        differ = sorted(set(documented.items()) ^ set(spec["instructions"].items()))
        raise GenError(f"spec/bytecode.json and the instruction table in SPEC.md differ: {differ}")
    return spec


def camel(name: str) -> str:
    head, *rest = name.split("_")
    return head + "".join(w.capitalize() for w in rest)


def bytecode_slot(bytecode: dict, fmt: dict, arg: str) -> str:
    """@@BYTECODE:group@@: a line per member of a group in spec/bytecode.json, as the pack's
    "bytecode" formats write it. A pack can write a group in more than one way: "group.variant"."""
    group = arg.split(".")[0]
    if group.startswith("$") or group not in bytecode:
        raise GenError(f"@@BYTECODE:{arg}@@: spec/bytecode.json has no '{group}'")
    if arg not in fmt.get("bytecode", {}):
        raise GenError(f"@@BYTECODE:{arg}@@: the pack has no \"bytecode\" format for '{arg}'")
    return "\n".join(fill(fmt["bytecode"][arg], id=k, ID=k.upper(), camel=camel(k), Camel=camel("_" + k),
                          value=v["bit"] if isinstance(v, dict) else v)
                     for k, v in bytecode[group].items())


@dataclass
class Message:
    id: str
    slot: str  # the slot that writes it: MESSAGES | BYTECODE_MESSAGES
    code: str | None  # the error code, for load problems
    parts: list[str | tuple[str, str]]  # literal text, or (parameter, "string" | "int")

    @property
    def params(self) -> list[tuple[str, str]]:
        return list(dict.fromkeys(p for p in self.parts if isinstance(p, tuple)))


MESSAGE_PART = re.compile(r"\{\{|\}\}|\{(\w+)(?::(int))?\}|[^{}]+|[{}]")


def load_messages(constants: dict[str, str]) -> dict[str, Message]:
    """spec/messages.json: every error message by id. constants are the {names} filled in here."""
    spec = json.loads((ROOT / "spec/messages.json").read_text(encoding="utf-8"))
    groups = [("MESSAGES", code, group) for code, group in spec["load"].items()]
    groups += [("MESSAGES", None, spec["runtime"]), ("BYTECODE_MESSAGES", None, spec["bytecode"])]
    out: dict[str, Message] = {}
    for slot, code, group in groups:
        if isinstance(group, str):  # a $comment
            continue
        for mid, text in group.items():
            if mid.startswith("$"):
                continue
            if mid in out:
                raise GenError(f"spec/messages.json: '{mid}' is listed twice")
            parts: list[str | tuple[str, str]] = []
            for m in MESSAGE_PART.finditer(text):
                if m.group(0) in "{}":
                    raise GenError(f"spec/messages.json: '{mid}' has a lone '{m.group(0)}'")
                name = m.group(1)
                if name and name not in constants:
                    parts.append((name, m.group(2) or "string"))
                    continue
                lit = constants[name] if name else {"{{": "{", "}}": "}"}.get(m.group(0), m.group(0))
                if parts and isinstance(parts[-1], str):
                    parts[-1] += lit
                else:
                    parts.append(lit)
            out[mid] = Message(mid, slot, code, parts)
            if len({n for n, _ in out[mid].params}) != len(out[mid].params):
                raise GenError(f"spec/messages.json: '{mid}' uses a parameter with two types")
    return out


def render_message(m: Message, fmt: dict, escapes: dict) -> str:
    """One message as a function of the runtime, as the pack's "messages" formats write it:

    string, int      how a parameter of that type is declared
    text, literal    a message with parameters, around {body}, and one without (default: "{body}")
    text_string, text_int   how a parameter appears inside the text
    escapes          characters to escape in the text, on top of JSON's escapes
    load, plain      the function: with an error code, and without
    """
    text = "".join(quote(p, {**escapes, **fmt.get("escapes", {})} if m.params else escapes)[1:-1] if isinstance(p, str)
                   else fill(fmt[f"text_{p[1]}"], name=p[0]) for p in m.parts)
    text = fill(fmt["text"] if m.params else fmt.get("literal", '"{body}"'), body=text)
    # Where a language joins strings with +, the text can start or end with an empty one.
    text = re.sub(r'^"" \+ | \+ ""$', "", text)
    params = ", ".join(fill(fmt[t], name=n) for n, t in m.params)
    return fill(fmt["load"] if m.code else fmt["plain"], id=m.id, params=params, text=text, code=json.dumps(m.code))


def used_messages(messages: dict[str, Message], pack: dict, pack_dir: Path, lang: str) -> set[str]:
    """The messages a pack's sources call. All of them, or "unused_messages" in the pack says why not:
    so a language can't word an error in its own way by accident."""
    # Any container that ends in "ref": a language may keep the bytecode's messages in a BytecodeMsg.
    ref = re.compile(rf"\b\w*{re.escape(pack['formats']['messages']['ref'])}(\w+)")
    used: set[str] = set()
    for path in sorted(pack_dir.iterdir()):
        if path.name == "pack.json":
            continue
        for n, line in enumerate(path.read_text(encoding="utf-8").split("\n")):
            for mid in ref.findall(line):
                if mid not in messages:
                    raise GenError(f"langs/{lang}/{path.name}:{n + 1}: spec/messages.json has no message '{mid}'")
                used.add(mid)
    unused = pack.get("unused_messages", {})
    missing = [mid for mid in messages if mid not in used and mid not in unused]
    if missing:
        raise GenError(f"langs/{lang}: no use of the message {', '.join(missing)} (spec/messages.json); "
                       f"if that is right, say why in the pack's \"unused_messages\"")
    stale = [mid for mid in unused if mid in used or mid not in messages]
    if stale:
        raise GenError(f"langs/{lang}/pack.json: \"unused_messages\" lists {', '.join(stale)}, which is used or doesn't exist")
    return used


def needs_feature(op: dict, feature: dict) -> bool:
    """An overload needs a micro-jet feature when its signature mentions one of the feature's
    types, or when the feature lists it by id."""
    words = set(re.findall(r"[a-z]+", op["sig"]))
    return bool(words & set(feature.get("types", []))) or op["id"] in feature.get("ops", [])


def fnv1a32(text: str) -> int:
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h

def rows(spec: dict) -> list[Row]:
    """Flatten the spec into one row per overload, in a fixed order shared by every runtime."""
    out: list[Row] = []

    def push(kind, token, op, prec=0, lazy=False, nonassoc=False):
        out.append(Row(len(out), kind, token, prec, lazy, nonassoc, op))

    for b in spec["binary"]:
        for o in b["overloads"]:
            push("binary", b["token"], o, b["prec"], b.get("lazy", False), b.get("assoc") == "none")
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


BOOLS = ("true", "false")


def fill(template: str, **fields) -> str:
    """Replace {name} placeholders; '{{' and '}}' are literal braces. Booleans print as BOOLS."""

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
        return (BOOLS[0] if v else BOOLS[1]) if isinstance(v, bool) else str(v)

    return re.sub(r"\{\{|\}\}|\{([A-Za-z0-9_]+)\}", sub, template)


def quote(s: str, escapes: dict | None = None) -> str:
    # JSON string syntax is valid in C++, JS, C#, Java, ... for the ASCII tokens we emit.
    # A pack can add escapes, e.g. C++ writes "?" as "\\?" so "??(" is never read as a trigraph.
    out = json.dumps(s)
    for raw, escaped in (escapes or {}).items():
        out = out.replace(raw, escaped)
    return out


def key_shapes(key: str) -> list[str]:
    """'binary:+(int,list<int>)' -> ['int', 'list<int>']"""
    inner = key[key.index("(", key.index(":") + 2) + 1:-1]
    out, depth, cur = [], 0, ""
    for c in inner:
        depth += c == "<"
        depth -= c == ">"
        if c == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += c
    return out + ([cur] if cur else [])


def apply_profile(profile: dict, full_rows: list[Row], full_table: list) -> tuple[list[Row], list]:
    """Keep only the overloads a profile supports (a runtime that implements a subset of Jet).

    Resolution must not change: the table is the full one with the other overloads dropped, so a
    call picks the same overload as in every other runtime. And a call whose argument shapes and
    result are all supported must not land on a dropped overload, or a rule the profile can
    express would be refused; the generator stops and names it instead.
    """
    by_id = {r.op["id"]: r for r in full_rows}
    ids = profile["ops"]
    for i in ids:
        if i not in by_id:
            raise GenError(f"{profile['$file']}: '{i}' is not an overload in spec/jet.spec.json")
    if len(set(ids)) != len(ids):
        raise GenError(f"{profile['$file']}: an overload is listed twice")
    keep = [r for r in full_rows if r.op["id"] in set(ids)]
    remap = {r.index: i for i, r in enumerate(keep)}
    rows_out = [Row(i, r.kind, r.token, r.prec, r.lazy, r.nonassoc, r.op) for i, r in enumerate(keep)]
    types = set(profile["types"])
    table = []
    for e in full_table:
        if e.op in remap:
            table.append(resolve.Entry(e.key, remap[e.op], e.rule, e.fnret))
            continue
        shapes = key_shapes(e.key)
        # A result rule ($0, el$0, ...) derives from the arguments, which are all supported here.
        result_ok = e.rule in types or "$" in e.rule
        if shapes and result_ok and all(s in types for s in shapes):
            raise GenError(f"{profile['$file']}: '{e.key}' resolves to {full_rows[e.op].op['id']}, "
                           f"which the profile leaves out; add it to \"ops\"")
    return rows_out, table


def generate(spec: dict, pack: dict, pack_dir: Path, lang: str, line_directives: bool = False) -> str:
    global BOOLS
    BOOLS = tuple(pack.get("bools", ("true", "false")))
    all_rows = rows(spec)
    profile = None
    if pack.get("profile"):
        profile_path = ROOT / pack["profile"]
        profile = json.loads(profile_path.read_text(encoding="utf-8"))
        profile["$file"] = pack["profile"]
    fmt: dict = pack["formats"]
    escapes = pack.get("string_escapes", {})

    def string_literal(s: str) -> str:
        return quote(s, escapes)

    ops_file = pack["ops"]
    ops_text = (pack_dir / ops_file).read_text(encoding="utf-8")

    try:
        table = resolve.build(all_rows)
    except resolve.ResolveError as e:
        raise GenError(str(e)) from e
    if profile:
        all_rows, table = apply_profile(profile, all_rows, table)
    if pack.get("resolve_sorted"):
        # For runtimes that look keys up by binary search (strcmp order).
        table = sorted(table, key=lambda e: e.key.encode())
    check_tags(ops_text, all_rows, f"langs/{lang}/{ops_file}", "spec/micro.json" if profile else "spec/jet.spec.json")
    # Every overload gets a named constant in the runtime's Op enum ("op_enum"), and the
    # resolve table and evaluator refer to it by name ("op_ref") rather than by number.
    def op_ref(r: Row) -> str:
        return fill(fmt["op_ref"], id=r.op["id"], index=r.index)

    op_enum = fmt.get("op_enum_sep", "\n").join(fill(fmt["op_enum"], id=r.op["id"], index=r.index) for r in all_rows)

    # Optional features (micro-jet's compile-time flags): in its own pack, an overload that
    # needs one is only compiled when the feature's macro ("feature_macro") is on.
    bytecode = load_bytecode()
    features = bytecode["features"] if "feature_macro" in fmt else {}
    for name, f in bytecode["features"].items():
        for i in f.get("ops", []):
            if i not in {r.op["id"] for r in all_rows}:
                raise GenError(f"spec/bytecode.json: feature '{name}' lists '{i}', which is not a supported overload")

    def op_features(r: Row) -> list[str]:
        return [name for name, f in features.items() if needs_feature(r.op, f)]

    def feature_cond(r: Row) -> str:
        return " && ".join(fill(fmt["feature_macro"], ID=name.upper()) for name in op_features(r))

    def guarded(text: str, r: Row) -> str:
        if not op_features(r):
            return text
        return "\n".join([fill(fmt["feature_if"], cond=feature_cond(r)), text, fmt["feature_endif"]])

    resolve_rows = fmt.get("resolve_sep", "\n").join(
        guarded(fill(fmt["resolve"], key=string_literal(e.key), op=op_ref(all_rows[e.op]),
                     rule=string_literal(e.rule), fnret=string_literal(e.fnret)), all_rows[e.op])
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

    # Counting work (SPEC.md, Work): the pack's "work" formats wrap an argument {v} in the call that
    # counts its items ("items"), its text ("text") or both ("texts", for a list of strings). "own" is
    # one more argument for the overloads that count more themselves. Packs that evaluate the arguments
    # before the call ("arg_bind") count each right after its evaluation, so that the order is the same. A pack without them, micro-jet's,
    # would have no limit, so all are required.
    work = fmt["work"]

    def counted(r: Row, i: int, value: str) -> str:
        p = params(r.op["sig"])[i]
        has_lambda = any(param_kind(q) == "fn" for q in params(r.op["sig"]))
        how = "text" if p == "string" else "texts" if p == "list<string>" else "items" if p.startswith("list<") else None
        if how is None or r.op.get("work") == "free" or has_lambda:  # each call of a lambda counts itself
            return value
        return fill(work[how], v=value, i=i, per=spec["limits"]["work_text"])

    cases = []
    for r in all_rows:
        if r.op.get("work") not in (None, "free", "own"):
            raise GenError(f"spec: '{r.op['id']}' has an unknown \"work\"")
        ps = params(r.op["sig"])
        binds, args = [], []
        for i, p in enumerate(ps):
            kind = param_kind(p)
            if kind == "fn":
                args.append(fill(fmt["arg_lambda"], i=i))
                continue
            if (r.lazy is True and i > 0) or r.lazy == "all":
                # Lazy operands are passed as a callable that evaluates the operand on demand:
                # "lazy": true delays the right side only, "lazy": "all" every operand.
                value = pack["extract"][kind].replace("{v}", fill(fmt["arg_lazy"], i=i))
                args.append(fill(fmt["thunk"], expr=value))
            else:
                value = pack["extract"][kind].replace("{v}", fill(fmt["arg_ref"], i=i))
                bind, count = fill(fmt["arg_bind"], i=i), counted(r, i, value)
                binds.append(bind)
                if bind and count != value:
                    binds.append(count + ";")
                args.append(value if bind else count)
        if r.op.get("work") == "own" and work["own"]:
            args.append(work["own"])

        call = fill(fmt["call"], id=r.op["id"], args=", ".join(args))
        # Only compiled when the features the overload needs are built in.
        # "eval_case_catch" is for "lazy": "all", which can catch an error of its operands.
        case = fmt.get("eval_case_catch", fmt["eval_case"]) if r.lazy == "all" else fmt["eval_case"]
        cases.append(guarded(fill(case, op=op_ref(r), index=r.index, id=r.op["id"], bind=" ".join(binds), result=call), r))

    # micro-jet's overloads as its bytecode numbers them (spec/micro.json's ops in spec order), for
    # runtimes that compile rules to micro-jet bytecode ("micro_op"; see SPEC.md, Bytecode).
    micro_ops, micro_hash = "", ""
    if "micro_op" in fmt:
        micro = json.loads((ROOT / "spec/micro.json").read_text(encoding="utf-8"))
        full = rows(spec)
        keep = [r for r in full if r.op["id"] in set(micro["ops"])]
        joins = {full[e.op].op["id"] for e in resolve.build(full) if e.rule == "join$0$1"}

        def micro_mask(r: Row) -> int:
            return sum(f["bit"] for f in bytecode["features"].values() if needs_feature(r.op, f))

        micro_ops = fmt.get("micro_op_sep", "\n").join(
            fill(fmt["micro_op"], id=r.op["id"], micro=i, sig=string_literal(r.op["sig"]), join=r.op["id"] in joins, features=micro_mask(r))
            for i, r in enumerate(keep))
        micro_hash = "0x%08X" % fnv1a32(",".join(r.op["id"] for r in keep))

    c = pack["comment"]
    directive = pack.get("line_directive") if line_directives else None
    slots = {
        "NOTICE": (f"{c} Jet, https://github.com/hansbinderup/jet. Copyright (c) 2026 Hans Binderup. SPDX-License-Identifier: MIT\n"
                   f"{c} GENERATED from spec/jet.spec.json and langs/{lang}/ by generator/generate.py. Do not edit."),
        "VERSION": string_literal(spec["version"]),
        "KEYWORDS": ", ".join(string_literal(k) for k in spec["keywords"]),
        "MAX_DEPTH": str(spec["limits"]["max_depth"]),
        "MAX_WORK": str(spec["limits"]["max_work"]),
        "WORK_TEXT": str(spec["limits"]["work_text"]),
        "BINARY": fmt.get("binary_sep", "\n").join(binary),
        "UNARY": fmt.get("unary_sep", ", ").join(unary),
        "METHODS": fmt.get("method_sep", ", ").join(methods),
        "RESOLVE": resolve_rows,
        "RESOLVE_COUNT": str(len(table)),
        "OPS": splice(ops_text, f"langs/{lang}/{ops_file}", directive, {
            r.op["id"]: (fill(fmt["feature_if"], cond=feature_cond(r)), fmt["feature_endif"])
            for r in all_rows if op_features(r)}),
        "OP_ENUM": op_enum,
        "OP_NAMES": ", ".join(r.op["id"] for r in all_rows),
        "MICRO_OPS": micro_ops,
        "MICRO_OPS_HASH": micro_hash,
        # FNV-1a over the overload ids in table order. Bytecode records it, so a runtime whose ops
        # are numbered differently (another release or spec) refuses that bytecode.
        "OPS_HASH": "0x%08Xu" % fnv1a32(",".join(r.op["id"] for r in all_rows)),
        "OP_SIGS": fmt.get("op_sig_sep", ",\n").join(fill(fmt["op_sig"], id=r.op["id"], sig=string_literal(r.op["sig"]))
                                                     for r in all_rows) if "op_sig" in fmt else "",
        # Each overload's parameter and result types, packed for micro-jet's bytecode verifier.
        "OP_TYPES": fmt.get("op_type_sep", ",\n").join(
            fill(fmt["op_type"], id=r.op["id"], **op_type_codes(r.op["sig"], bytecode["types"]))
            for r in all_rows) if "op_type" in fmt else "",
        "EVAL_CASES": "\n".join(cases),
        "OP_FEATURES": fmt.get("op_feature_sep", ",\n").join(
            fill(fmt["op_feature"], id=r.op["id"], mask=" | ".join(fill(fmt["feature_bit"], ID=f.upper()) for f in op_features(r)) or "0")
            for r in all_rows) if "op_feature" in fmt else "",
    }
    if "messages" in fmt:
        messages = load_messages({"max_depth": str(spec["limits"]["max_depth"]), "version": spec["version"]})
        used = used_messages(messages, pack, pack_dir, lang)
        for name in ("MESSAGES", "BYTECODE_MESSAGES"):
            slots[name] = "\n".join(render_message(m, fmt["messages"], escapes) for m in messages.values()
                                    if m.slot == name and m.id in used)
    template = (pack_dir / pack["template"]).read_text(encoding="utf-8")

    template_name = f"langs/{lang}/{pack['template']}"

    def slot(m: re.Match) -> str:
        name, arg = m.group(1), m.group(2)
        if name == "INCLUDE":
            return "\n".join(expand(splice((pack_dir / arg).read_text(encoding="utf-8"), f"langs/{lang}/{arg}", directive)))
        if name == "BYTECODE":
            return bytecode_slot(bytecode, fmt, arg or "")
        if name not in slots:
            raise GenError(f"{template_name}: unknown slot @@{name}@@")
        return slots[name]

    def expand(text: str, resume: str | None = None) -> list[str]:
        """Fill the slots in a template or an included file. resume is the line directive to put
        after a slot of several lines, so that compiler errors point at the template again."""
        out: list[str] = []
        for n, line in enumerate(text.split("\n")):
            replaced = re.sub(r"@@([A-Z_]+)(?::([\w.\-/]+))?@@", slot, line)
            indent = line[:len(line) - len(line.lstrip())]
            if indent and line.lstrip().startswith("@@"):
                # A slot that starts an indented line is a block: indent every line of it
                # (Python needs this; spliced files are written unindented).
                replaced = "\n".join(indent + x if x.strip() and i else x
                                      for i, x in enumerate(replaced.split("\n")))
            out.append(replaced)
            # With line directives on (development builds), compiler errors point at the
            # template or the pack file you edit instead of the generated output.
            if resume and replaced != line and "\n" in replaced:
                out.append(fill(resume, line=n + 2, file=template_name))
        return out

    out = expand(template, directive)
    if directive:
        out.insert(1, fill(directive, line=2, file=template_name))
    return "\n".join(out)


def op_type_codes(sig: str, types: dict) -> dict:
    """A signature such as "list<T>, int -> T" packed one byte per type, for micro-jet's bytecode
    verifier: the base in the low 3 bits (bool 1, int 2, double 3, string 4, the type variable
    T 5) and the list depth above them (times 8); 0 for no parameter. An overload that takes a
    lambda is only ever compiled to a loop, never called: all zero."""
    bases = {**types, "T": len(types) + 1}

    def code(t: str) -> int:
        t = t.strip()
        depth = 0
        while t.startswith("list<") and t.endswith(">"):
            t, depth = t[5:-1].strip(), depth + 1
        if t not in bases or depth > 3:
            raise GenError(f"signature '{sig}': micro-jet's verifier can't describe '{t}'")
        return bases[t] + 8 * depth

    params, ret = sig.rsplit("->", 1)
    parts, depth, cur = [], 0, ""
    for c in params:
        depth += c == "<"
        depth -= c == ">"
        if c == "," and depth == 0:
            parts.append(cur)
            cur = ""
        else:
            cur += c
    parts.append(cur)
    if "fn<" in params:
        return {"p0": 0, "p1": 0, "p2": 0, "ret": 0}
    if len(parts) > 3:
        raise GenError(f"signature '{sig}': micro-jet's verifier takes at most 3 parameters")
    codes = [code(x) for x in parts] + [0] * (3 - len(parts))
    return {"p0": codes[0], "p1": codes[1], "p2": codes[2], "ret": code(ret)}


TAG = re.compile(r"jet:op\s+([A-Za-z_][A-Za-z0-9_]*)")
IDE_BEGIN, IDE_END = "jet:ide-only:begin", "jet:ide-only:end"


def check_tags(text: str, all_rows: list[Row], where: str, source: str = "spec/jet.spec.json") -> None:
    """Every overload in the spec must have exactly one tagged implementation, and nothing else may be tagged."""
    lines = text.split("\n")
    found: dict[str, int] = {}
    for n, line in enumerate(lines):
        m = TAG.search(line)
        if not m:
            continue
        op = m.group(1)
        if op in found:
            raise GenError(f"{where}:{n + 1}: '{op}' is tagged twice (also line {found[op]})")
        found[op] = n + 1
        following = "\n".join(lines[n + 1:n + 4])
        # The function may carry a prefix, e.g. microjet__op_add_int in C, which has no namespaces.
        if not re.search(rf"(?:\b|_){re.escape(op)}\s*[(<]", following):
            raise GenError(f"{where}:{n + 1}: the tag 'jet:op {op}' must be followed by a function named '{op}'")
    ids = [r.op["id"] for r in all_rows]
    missing = [i for i in ids if i not in found]
    if missing:
        raise GenError(f"{where}: no implementation tagged for {', '.join(missing)}")
    unknown = [i for i in found if i not in ids]
    if unknown:
        raise GenError(f"{where}: tagged '{unknown[0]}' (line {found[unknown[0]]}) is not in {source}")


def braces(line: str) -> int:
    """{ minus } in a line of C-like code, ignoring string and character literals and // comments."""
    depth, quote, i = 0, "", 0
    while i < len(line):
        c = line[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == quote:
                quote = ""
        elif c in "\"'":
            quote = c
        elif line.startswith("//", i):
            break
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
        i += 1
    return depth


def splice(text: str, where: str, directive: str | None, guards: dict[str, tuple[str, str]] | None = None) -> str:
    """Drop IDE-only blocks; with a line directive format, map lines back to the source file.

    guards maps an overload id to the (open, close) lines that wrap its tagged function, for
    overloads that are only compiled with some features (see "features" in a pack).
    """
    out: list[str] = []
    skipping = False
    guard_depth = None  # brace depth inside a guarded function, once its body has opened
    if directive:
        out.append(fill(directive, line=1, file=where))
    for n, line in enumerate(text.rstrip("\n").split("\n")):
        if IDE_BEGIN in line:
            skipping = True
            continue
        if IDE_END in line:
            skipping = False
            if directive:
                out.append(fill(directive, line=n + 2, file=where))
            continue
        if skipping:
            continue
        tag = TAG.search(line) if guards else None
        if tag and tag.group(1) in guards:
            close = guards[tag.group(1)][1]
            out.append(guards[tag.group(1)][0])
            if directive:
                out.append(fill(directive, line=n + 1, file=where))
            guard_depth = 0
            out.append(line)
            continue
        out.append(line)
        if guard_depth is not None:
            opened = guard_depth > 0 or "{" in line
            guard_depth += braces(line)
            if opened and guard_depth <= 0:
                out.append(close)
                if directive:
                    out.append(fill(directive, line=n + 2, file=where))
                guard_depth = None
    if skipping:
        raise GenError(f"{where}: '{IDE_BEGIN}' without '{IDE_END}'")
    if guard_depth is not None:
        raise GenError(f"{where}: a guarded function does not end")
    return "\n".join(out)


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("langs", nargs="*", help="language packs to generate (default: all)")
    ap.add_argument("--line-directives", action="store_true",
                    help="map compiler errors back to langs/ files (development builds; not for releases)")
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
            out.write_text(generate(spec, pack, pack_dir, lang, args.line_directives), encoding="utf-8")
            print(f"{lang}: wrote {out.relative_to(ROOT) if out.is_relative_to(ROOT) else out}")
            # More files from the same pack and slots, such as an optional module.
            for name, template in pack.get("extra_outputs", {}).items():
                extra = args.out / name
                extra.write_text(generate(spec, {**pack, "template": template}, pack_dir, lang, args.line_directives), encoding="utf-8")
                print(f"{lang}: wrote {extra.relative_to(ROOT) if extra.is_relative_to(ROOT) else extra}")
    except GenError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
