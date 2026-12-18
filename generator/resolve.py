"""Precomputes overload resolution for the runtimes.

Runtimes describe types as plain strings ("int", "list<Order>", "?" for the
element type of an empty list). To pick an overload they reduce each
argument type to a *shape* and look the call up in a table built here:

    key   "binary:+(int,double)"   ->  op 9 (add_double), result "double"
    key   "method:map(list<*>,fn)" ->  op 48 (map), result "list$fn"

Shapes: bool, int, double, string, * (anything else: records, nested
lists), and list<S> for each of those plus list<?> (an empty list literal). That is enough because the
spec only ever constrains primitives and lists of primitives; generic
overloads (list<T>) match every list shape and compute their result with a
small rule (below) from the real argument types.

Result rules (each runtime implements these few cases, nothing else):
    a type string  the result is that type
    $0             same type as argument 0
    el$0           element type of argument 0 (a list)
    join$0$1       common type of arguments 0 and 1 (may fail: no overload)
    list$fn        list of whatever the lambda returns
Lambda parameters are always the element type of argument 0. A lambda's
required result type may list alternatives, e.g. "int|double|string": the
runtimes accept a lambda whose result is assignable to any of them.
"""

from __future__ import annotations

import itertools
from dataclasses import dataclass

PRIMS = ("bool", "int", "double", "string", "json")
SCALAR_SHAPES = PRIMS + ("*",)
SHAPES = SCALAR_SHAPES + tuple(f"list<{s}>" for s in SCALAR_SHAPES + ("?",))


class ResolveError(Exception):
    pass


# ---------------------------------------------------------------- types as tuples
# ("prim", name) | ("list", t) | ("var", name) | ("fn", param, ret) | ("union", [names]) | ("unknown",) | ("opaque",)

def parse(src: str):
    toks, i = [], 0
    s = src.replace(" ", "")
    while i < len(s):
        if s[i].isalpha():
            j = i
            while j < len(s) and (s[j].isalnum() or s[j] == "_"):
                j += 1
            toks.append(s[i:j])
            i = j
        else:
            toks.append(s[i])
            i += 1
    pos = 0

    def one():
        nonlocal pos
        name = toks[pos]
        pos += 1
        if name in ("list", "fn"):
            assert toks[pos] == "<", src
            pos += 1
            a = one()
            if name == "fn":
                assert toks[pos] == ",", src
                pos += 1
                r = one()
                if toks[pos] == "|":  # a lambda may return one of several primitives: fn<T, int|double>
                    names = [show(r)]
                    while toks[pos] == "|":
                        pos += 1
                        names.append(show(one()))
                    if any(n not in PRIMS for n in names):
                        raise ResolveError(f"spec: only primitives can be combined with '|' in '{src}'")
                    r = ("union", names)
                assert toks[pos] == ">", src
                pos += 1
                return ("fn", a, r)
            assert toks[pos] == ">", src
            pos += 1
            return ("list", a)
        if name in PRIMS:
            return ("prim", name)
        if len(name) == 1 and name.isupper():
            return ("var", name)
        raise ResolveError(f"spec: unsupported type '{name}' in '{src}'")

    t = one()
    if pos != len(toks):
        raise ResolveError(f"spec: invalid type '{src}'")
    return t


def shape_type(shape: str):
    if shape.startswith("list<"):
        return ("list", shape_type(shape[5:-1]))
    if shape == "?":
        return ("unknown",)
    if shape == "*":
        return ("opaque",)
    return ("prim", shape)


def show(t) -> str:
    k = t[0]
    if k == "prim":
        return t[1]
    if k == "list":
        return f"list<{show(t[1])}>"
    if k == "var":
        return t[1]
    if k == "fn":
        return f"fn<{show(t[1])}, {show(t[2])}>"
    if k == "union":
        return "|".join(t[1])
    return "?" if k == "unknown" else "*"


def assignable(frm, to) -> bool:
    if frm[0] == "unknown" or frm == to:
        return True
    if frm == ("prim", "int") and to == ("prim", "double"):
        return True
    if frm[0] == "list" and to[0] == "list":
        return assignable(frm[1], to[1])
    return False


def join(a, b):
    if assignable(a, b):
        return a if b[0] == "unknown" else b
    if assignable(b, a):
        return a
    if a[0] == "list" and b[0] == "list":
        el = join(a[1], b[1])
        return el and ("list", el)
    return None


def match(p, actual, env: dict) -> bool:
    if p[0] == "var":
        bound = env.get(p[1])
        if bound is None:
            env[p[1]] = actual
            return True
        j = join(bound, actual)
        if j is None:
            return False
        env[p[1]] = j
        return True
    if p[0] == "list":
        if actual[0] == "unknown":
            return True
        return actual[0] == "list" and match(p[1], actual[1], env)
    return assignable(actual, p)


# ---------------------------------------------------------------- rules

def lambda_rule(params) -> None:
    """Every fn<A, R> parameter must take the element type of argument 0."""
    for p in params:
        if p[0] == "fn":
            if not (params[0][0] == "list" and params[0][1] == p[1] and p[1][0] == "var"):
                raise ResolveError("spec: a lambda must take the element type of the first argument (list<T>, fn<T, ...>)")


def result_rule(sig: str, params, ret) -> str:
    def contains_var(t) -> bool:
        return t[0] == "var" or (t[0] in ("list", "fn") and any(contains_var(x) for x in t[1:]))

    if not contains_var(ret):
        return show(ret)
    sources = {}  # var -> list of rules for where it comes from
    for i, p in enumerate(params):
        if p[0] == "var":
            sources.setdefault(p[1], []).append(("self", i))
        elif p[0] == "list" and p[1][0] == "var":
            sources.setdefault(p[1][1], []).append(("elem", i))
        elif p[0] == "fn" and p[2][0] == "var" and p[2][1] not in sources:
            sources.setdefault(p[2][1], []).append(("fn", i))
    if ret[0] == "var":
        src = sources.get(ret[1], [])
        if src == [("elem", 0)]:
            return "el$0"
        if src == [("self", 0)]:
            return "$0"
    if ret[0] == "list" and ret[1][0] == "var":
        src = sources.get(ret[1][1], [])
        if src == [("elem", 0)]:
            return "$0"
        if src == [("elem", 0), ("elem", 1)]:
            return "join$0$1"
        if src == [("fn", 1)]:
            return "list$fn"
    raise ResolveError(f"spec: no result rule for signature '{sig}'; add one to generator/resolve.py and every core")


@dataclass
class Entry:
    key: str
    op: int
    rule: str
    fnret: str  # required lambda result type, or "" if any


def build(rows) -> list[Entry]:
    """rows: generate.Row list (index, kind, token, op.sig). Returns the lookup table."""
    groups: dict[tuple[str, str], list] = {}
    for r in rows:
        groups.setdefault((r.kind, r.token), []).append(r)

    table: list[Entry] = []
    for (kind, token), overloads in groups.items():
        parsed = []
        for r in overloads:
            sig = r.op["sig"]
            arrow = sig.rfind("->")
            ps, depth, cur = [], 0, ""
            for c in sig[:arrow]:
                depth += c == "<"
                depth -= c == ">"
                if c == "," and depth == 0:
                    ps.append(parse(cur))
                    cur = ""
                else:
                    cur += c
            ps.append(parse(cur))
            ret = parse(sig[arrow + 2:])
            lambda_rule(ps)
            fnret = next((show(p[2]) for p in ps if p[0] == "fn" and p[2][0] != "var"), "")
            parsed.append((r, ps, ret, result_rule(sig, ps, ret), fnret))

        for arity in sorted({len(p[1]) for p in parsed}):
            fn_positions = {i for _, ps, _, _, _ in parsed if len(ps) == arity for i, p in enumerate(ps) if p[0] == "fn"}
            choices = [("fn",) if i in fn_positions else SHAPES for i in range(arity)]
            for combo in itertools.product(*choices):
                for r, ps, ret, rule, fnret in parsed:
                    if len(ps) != arity:
                        continue
                    env: dict = {}
                    ok = True
                    for p, shape in zip(ps, combo):
                        if p[0] == "fn":
                            ok = shape == "fn"
                        else:
                            ok = shape != "fn" and match(p, shape_type(shape), env)
                        if not ok:
                            break
                    if ok:
                        table.append(Entry(f"{kind}:{token}({','.join(combo)})", r.index, rule, fnret))
                        break
    return table
