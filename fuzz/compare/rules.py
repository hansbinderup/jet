"""Makes random rules with inputs for compare.py: valid ones, which get past the type checker and into
the operators, and broken ones, to compare the problems and errors the runtimes report.

Every operator and method comes from spec/jet.spec.json, so a new one is used without a change here.
"""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SPEC = json.loads((ROOT / "spec" / "jet.spec.json").read_text(encoding="utf-8"))

# How tightly an expression binds, to know where it needs parentheses: 0 is if and ?:, then the "prec"
# of the binary operators.
UNARY, POSTFIX = 90, 100

SCALARS = ["bool", "int", "double", "string"]
# The host functions every runner in runners/ registers.
HOST = [
    ("limit", "double, double, double -> double"),
    ("count_keys", "json -> int"),
    ("echo", "json -> json"),
    ("bad_result", "int -> int"),
    ("boom", "int -> int"),
]

INTS = [0, 0, 1, 1, 2, 3, 5, 7, 10, 12, 31, 60, 100, 365, 999, 86399, 86400, 2**31 - 1, 2**31, 2**32, 10**15, 2**53 - 1]
DOUBLES = [0.0, 0.5, 1.0, 1.5, 2.5, 0.1, 0.2, 0.3, 3.0, 9.99, 1e-7, 1.005, 123456789.125, 1e15, 2.0**53, 1e16, 1e21, 1.5e300,
           1.7976931348623157e308, 5e-324, 2.2250738585072014e-308, 4.35, 0.49999999999999994, 1e-6, 1e20, 2.0**63, 0.7, 1 / 3]
STRINGS = ["", "", "a", "b", "A", "abc", "Hello World", " a b ", "a,b,,c", ",", "é", "e\u0301", "ß", "İ", "ﬁ", "😀", "a😀b", "👨‍👩‍👧",
           "🇩🇰", "\r\n", "a\r\nb", "\t x \n", "\u00a0x", "\ufffd", "\uffff", "\u2028", "\\", "'", '"', "null", "true", "aaa", "aa", "\u0001", "\u000b\f"]
NUMBERS = ["0", "42", "-7", "+5", "007", "3.5", "-0", "-0.0", "1e3", "1E+3", ".5", "5.", "1e400", "1e-400", "9007199254740991", "9007199254740993",
           "9223372036854775807", "-9223372036854775808", "9223372036854775808", " 1", "1_000", "0x10", "inf", "NaN", "", "-", "٣", "1.7976931348623159e308"]
TIMES = ["2026-12-18", "2026-12-18T09:30", "2026-12-18T09:30:15Z", "2026-12-18T10:30:15+01:00", "2024-02-29", "2023-02-29", "1900-02-29",
         "0000-01-01", "9999-12-31T23:59:59Z", "9999-12-31T23:59:59-23:59", "1969-12-31T23:59:59.999Z", "2026-12-18 09:30", "2026-13-01",
         "2026-12-18T24:00", "2026-12-18T09:30:60Z", "2026-12-18T09:30+24:00", "2026-1-1", "2026-12-18T09:30:15.5+05:30", "2026-12-18\n", "2026-12-18t09:30z"]
# Parameters where nearly every int is an error: what makes sense there instead.
SMALL = {"index", "json_at", "take", "skip", "substring", "substring_from", "round_digits", "pow_int", "add_months", "add_days"}
CLOCK = {"date_of_time", "datetime_of_time", "year", "month", "day", "hour", "minute", "second", "weekday", "add_days", "add_months", "days_between"}
KEYED = {"json_key", "json_get", "json_has"}
# The json values an operation works on: with any others, nearly every rule would only fail.
JSON_KINDS = {
    "json_as_bool": bool, "coalesce_bool": bool, "json_as_int": int, "coalesce_int": int, "json_as_double": (int, float),
    "coalesce_double": (int, float), "json_as_string": str, "coalesce_string": str, "json_as_list": list, "json_at": list,
    "json_key": dict, "json_get": dict, "json_has": dict, "json_keys": dict, "size_json": (list, dict), "count_keys": (list, dict),
}
KEYS = ["a", "b", "c", "items", "é", "a b", ""]
FIELDS = ["x", "y", "name", "price", "tags", "next"]


def split_types(text):
    """'list<T>, fn<T, U>' -> ['list<T>', 'fn<T, U>']"""
    out, depth, start = [], 0, 0
    for i, c in enumerate(text):
        depth += (c == "<") - (c == ">" and text[i - 1] != "-")
        if c == "," and depth == 0:
            out.append(text[start:i].strip())
            start = i + 1
    return out + [text[start:].strip()]


def operations():
    """[(kind, name, precedence, chains, id, parameters, result)] for everything a rule can call."""
    out = []

    def add(kind, entry, prec=POSTFIX, chains=True):
        for o in entry["overloads"]:
            params, result = o["sig"].rsplit("->", 1)
            out.append((kind, entry.get("token") or entry.get("name", "[]"), prec, chains, o["id"], split_types(params), result.strip()))

    for op in SPEC["binary"]:
        add("binary", op, op["prec"], op.get("assoc") != "none")
    for op in SPEC["unary"]:
        add("unary", op, UNARY)
    add("index", SPEC["index"])
    for m in SPEC["methods"]:
        add("method", m)
    for name, sig in HOST:
        add("method", {"name": name, "overloads": [{"id": name, "sig": sig}]})
    return out


OPERATIONS = operations()


def bind(pattern, wanted):
    """The type variables that make a signature's result the wanted type, or None if it can't be."""
    if len(pattern) == 1:
        return {pattern: wanted}
    if pattern.startswith("list<") and wanted.startswith("list<"):
        return bind(pattern[5:-1], wanted[5:-1])
    return {} if pattern == wanted else None


def fill(pattern, types):
    if pattern.startswith("list<"):
        return f"list<{fill(pattern[5:-1], types)}>"
    return types.get(pattern, pattern)


def json_paths(path, value):
    """Every value inside a json input, with the expression that reads it."""
    yield path, value
    if isinstance(value, list):
        for i, x in enumerate(value):
            yield from json_paths(f"{path}[{i}]", x)
    elif isinstance(value, dict):
        for k, x in value.items():
            plain = re.fullmatch(r"[a-z]+", k) and k not in SPEC["keywords"]
            yield from json_paths(f"{path}.{k}" if plain else f"{path}['{k}']", x)


def quote(r, s):
    """A string as a Jet literal, sometimes with escapes it doesn't need."""
    q = r.choice("'\"")
    out = []
    for c in s:
        if c in "\n\t\r":
            out.append({"\n": "\\n", "\t": "\\t", "\r": "\\r"}[c])
        elif c in (q, "\\"):
            out.append("\\" + c)
        elif ord(c) < 32 or r.random() < 0.03:
            out.append("\\u{%x}" % ord(c))
        else:
            out.append(c)
    return q + "".join(out) + q


class Rule:
    """Random types and inputs, for a rule that uses them."""

    def __init__(self, r):
        self.r = r
        self.twin = False  # see laws.py: write the next expression in another way that means the same
        self.records = {}
        self.lambdas = 0
        for name in ["Item", "Order"][: r.choice([0, 1, 1, 2])]:
            # A record may hold the ones before it, and lists of itself.
            types = SCALARS * 2 + ["json", "list<int>", "list<string>", f"list<{name}>", *self.records]
            self.records[name] = {f: r.choice(types) for f in r.sample(FIELDS, r.randint(1, 3))}

        scope, self.inputs, declared = {}, {}, {}
        names = r.sample(["n", "x", "s", "xs", "flag", "order", "now"], r.randint(1, 4))
        for name in names + ["data"] * (r.random() < 0.5):
            kind = {"n": "int", "now": "int", "x": "double", "s": "string", "flag": "bool", "data": "json"}.get(name)
            t = kind if kind and r.random() < 0.7 else self.type([*self.records, "json"])
            declared[name] = t
            scope[name] = t
            if t in SCALARS and r.random() < 0.2:
                declared[name] += " = " + self.literal(t)[0]
                if r.random() < 0.5:
                    continue
            self.inputs[name] = self.value(t)
        self.scope, self.declared = scope, declared
        self.json = [p for name, t in declared.items() if t == "json" and name in self.inputs for p in json_paths(name, self.inputs[name])]

    def program(self, twins=False):
        """A random rule. With twins, every step is there twice, and the second must give the same (laws.py)."""
        r, scope = self.r, dict(self.scope)
        steps, twin = {}, {}
        for name in ["a", "b", "c", "d"][: r.choice([1, 1, 2, 2, 3, 4])]:
            t = self.type(scope.values())
            depth, state, lambdas = r.randint(1, 5), r.getstate(), self.lambdas
            text = self.expr(t, depth, scope)[0]
            if twins:
                r.setstate(state)
                self.twin, self.lambdas = True, lambdas
                twin[name] = self.expr(t, depth, scope)[0]
                self.twin = False
            steps[name] = self.space(text)
            scope[name] = t
            # JSON has no NaN and infinity, so outputs can't tell them apart.
            if t == "double" and r.random() < 0.5:
                steps[name + "_kind"] = f"if {name} != {name} then 'nan' else if {name} - {name} != 0.0 then 'infinite' else 'finite'"
        for name, text in twin.items():
            steps["twin_" + name] = write_out(text, twin)
        outputs = list(steps)
        if r.random() < 0.3:
            items = list(steps.items())
            r.shuffle(items)
            steps = dict(items)
        if r.random() < 0.3:
            outputs.append(r.choice(list(self.declared)))
        program = {"jet": "1"}
        if self.records:
            program["types"] = self.records
        return program | {"inputs": self.declared, "steps": steps, "outputs": outputs}

    # ---- types and values

    def type(self, near, depth=0):
        """A random type. json and records have no literals, so they need a value in `near`, a list of types."""
        r = self.r
        p = r.random()
        if p < 0.55 or depth > 1:
            return r.choice(SCALARS)
        if p < 0.75:
            near = [t for t in near if t in self.records or t == "json"]
            return r.choice(near or SCALARS)
        return f"list<{self.type(near, depth + 1)}>"

    def int(self):
        r = self.r
        v = r.choice([r.choice(INTS), r.choice(INTS), r.randint(0, 20), r.randint(0, 2 * 10**9)])
        return -v if r.random() < 0.25 else v

    def double(self):
        r = self.r
        v = r.choice([r.choice(DOUBLES), r.choice(DOUBLES), round(r.uniform(0, 1000), r.randint(0, 4)), r.random() * 10.0 ** r.randint(-20, 25)])
        return -v if r.random() < 0.25 else v

    def string(self):
        r = self.r
        p = r.random()
        if p < 0.1:
            return r.choice(NUMBERS)
        if p < 0.17:
            return r.choice(TIMES)
        return r.choice(STRINGS) + (r.choice(STRINGS) if r.random() < 0.3 else "")

    def value(self, t, depth=0):
        """A JSON value of a type, for the inputs."""
        r = self.r
        if t == "bool":
            return r.random() < 0.5
        if t == "int":
            p = r.random()
            if p < 0.05:
                return r.choice([2**63 - 1, -(2**63), 2**53, 2**53 + 1, 2**62])
            v = self.int()
            return float(v) if p < 0.12 else v
        if t == "double":
            return self.int() if r.random() < 0.15 else self.double()
        if t == "string":
            return self.string()
        if t == "json":
            p = r.random() if depth else r.uniform(0.25, 1)
            if depth > 3 or p < 0.3:
                return self.value(r.choice(SCALARS), depth) if r.random() < 0.85 else None
            if p < 0.5:
                return [self.value("json", depth + 1) for _ in range(r.randint(0, 3))]
            return {k: self.value("json", depth + 1) for k in r.sample(KEYS, r.randint(0, 4))}
        if t.startswith("list<"):
            n = 0 if depth > 3 else r.choice([0, 1, 2, 3, 3, 5, 20 if depth == 0 else 2])
            out = [self.value(t[5:-1], depth + 1) for _ in range(n)]
            return out + out[: r.randint(0, 2)]
        return {f: self.value(ft, depth + 1) for f, ft in self.records[t].items()}

    # ---- expressions: each function returns (text, precedence)

    def paren(self, e, least):
        """The expression where one that binds at least that tightly is needed, sometimes in parentheses anyway."""
        text, prec = e
        extra = self.r.random() < 0.04
        return f"({text})" if prec < least or extra or self.twin else text

    def whole(self, e):
        """The expression where any fits."""
        return f"({e[0]})" if self.twin else e[0]

    def literal(self, t, hint=None):
        r = self.r
        if t == "bool":
            return r.choice(["true", "false"]), POSTFIX
        if t in ("int", "double"):
            if t == "double":
                v = self.double()
            elif hint in SMALL and r.random() < 0.85:
                v = r.choice([0, 0, 0, 1, 1, 1, 2, 2, 3, 5, -1])
            elif hint in CLOCK and r.random() < 0.85:
                v = r.choice([r.randint(-(10**9), 2 * 10**9), r.randint(-62167219200, 253402300799), -62167219200, 253402300799])
            else:
                v = self.int()
            return repr(v).replace("inf", "1e308"), UNARY if repr(v)[0] == "-" else POSTFIX
        if t == "string":
            if hint == "time_of_string" and r.random() < 0.9:
                return quote(r, r.choice(TIMES)), POSTFIX
            if hint in ("int_of_string", "double_of_string") and r.random() < 0.9:
                return quote(r, r.choice(NUMBERS)), POSTFIX
            if hint in KEYED and r.random() < 0.9:
                return quote(r, r.choice(KEYS)), POSTFIX
            return quote(r, self.string()), POSTFIX
        if t.startswith("list<") and t != "list<json>":
            items = [self.literal(t[5:-1]) for _ in range(r.randint(1, 4))]
            if None not in items:
                return "[" + ", ".join(i[0] for i in items) + "]", POSTFIX
        return None  # a record or json, which have no literals

    def names(self, t, scope):
        """Everything in scope that has the type, with fields of records and members of json."""
        found = []
        for name, has in scope.items():
            if has == t:
                found += [name] * 3
            for field, ft in self.records.get(has, {}).items():
                if ft == t:
                    found.append(f"{name}.{field}")
            if has == "json" == t:
                found.append(f"{name}.{self.r.choice(KEYS[:4])}")
        return found

    def leaf(self, t, scope, hint=None):
        r = self.r
        names = self.names(t, scope)
        if names and r.random() < (0.3 if t in ("int", "string") and hint in SMALL | KEYED else 0.7):
            return r.choice(names), POSTFIX
        literal = self.literal(t, hint)
        if literal:
            return literal
        if names:
            return r.choice(names), POSTFIX
        return None

    def expr(self, t, depth, scope, hint=None):
        """A random expression of a type. When a record is wanted and there is none, it may not load."""
        r = self.r
        if t == "double" and r.random() < 0.12:
            t = "int"  # promoted
        if t == "json" and hint in JSON_KINDS and r.random() < 0.7:
            kinds = JSON_KINDS[hint]
            paths = [path for path, v in self.json if isinstance(v, kinds) and (kinds is bool or not isinstance(v, bool))]
            if paths:
                return r.choice(paths), POSTFIX
        if depth <= 0 or r.random() < 0.12:
            e = self.leaf(t, scope, hint)
            if e:
                return e
        if depth < -3:  # no way to make one here
            if t == "json":
                return f"echo({self.expr(self.type(scope.values()), 0, scope)[0]})", POSTFIX
            return "[]" if t.startswith("list<") else "missing", POSTFIX
        if r.random() < 0.08:
            c, a, b = self.expr("bool", depth - 1, scope), self.expr(t, depth - 1, scope), self.expr(t, depth - 1, scope)
            words, condition = (r.random() < 0.6) != self.twin, self.paren(c, 1)
            if words:
                return f"if {self.whole(c)} then {self.whole(a)} else {self.whole(b)}", 0
            return f"{condition} ? {self.whole(a)} : {self.whole(b)}", 0
        if t.startswith("list<") and r.random() < 0.2:
            return "[" + ", ".join(self.whole(self.expr(t[5:-1], depth - 1, scope)) for _ in range(r.randint(1, 3))) + "]", POSTFIX
        fits = [(op, types) for op in OPERATIONS if (types := bind(op[6], t)) is not None and (op[0] != "method" or op[1] not in ("boom", "bad_result") or r.random() < 0.05)]
        # Without json in reach, the json methods would mostly fail on a number.
        if not any("json" in has for has in scope.values()):
            fits = [f for f in fits if "json" not in f[0][5] or f[0][1] == "echo"]
        # Most operators that give any type take it from a list; don't let them crowd out the others.
        special = [f for f in fits if not f[1]]
        op, types = r.choice(special if special and r.random() < 0.8 else fits)
        return self.apply(op, dict(types), depth - 1, scope)

    def apply(self, op, types, depth, scope):
        r = self.r
        kind, name, prec, chains, id, params, _ = op
        for p in params:  # type variables that only the parameters have
            for v in re.findall(r"\b[A-Z]\b", p.split(",")[0]):
                types.setdefault(v, self.type(scope.values(), 1))
        args = []
        for p in params:
            if p.startswith("fn<"):
                takes, gives = split_types(p[3:-1])
                param = f"v{self.lambdas}"
                self.lambdas += 1
                body = self.expr(fill(r.choice(gives.split("|")), types), min(depth, 2), scope | {param: fill(takes, types)} if r.random() < 0.8 else {param: fill(takes, types)})
                args.append((f"{param} => {self.whole(body)}", 0))
            elif p == "json" and name in ("echo", "count_keys") and r.random() < 0.5:
                args.append(self.expr(self.type(scope.values()), depth, scope))  # which take any value
            else:
                args.append(self.expr(fill(p, types), depth, scope, id))
        if kind == "unary":
            return name + self.paren(args[0], UNARY), UNARY
        if kind == "binary":
            return f"{self.paren(args[0], prec if chains else prec + 1)} {name} {self.paren(args[1], prec + 1)}", prec
        if kind == "index":
            return f"{self.paren(args[0], POSTFIX)}[{args[1][0]}]", POSTFIX
        function, receiver, safe = (r.random() < 0.3) != self.twin, self.paren(args[0], POSTFIX), r.random() < 0.9
        if function:
            return f"{name}({', '.join(a[0] for a in args)})", POSTFIX
        if receiver[0].isdigit() and safe:
            receiver = f"({receiver})"
        return f"{receiver}.{name}({', '.join(a[0] for a in args[1:])})", POSTFIX

    def space(self, text):
        """Other whitespace between the tokens, now and then: it must not matter, except to line and column."""
        r = self.r
        if r.random() > 0.1:
            return text
        return "".join(t if t != " " else r.choice([" ", "  ", "\n", "\t", "\r\n"]) for t in tokens(text))


TOKEN = re.compile(r"""\s|'(?:\\.|[^'\\])*'|"(?:\\.|[^"\\])*"|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?|\w+|=>|==|!=|<=|>=|&&|\|\||\?\?|.""", re.S)


def tokens(text):
    return TOKEN.findall(text)


def write_out(text, steps):
    """The expression with what the steps say instead of their names."""
    ts = tokens(text)
    return "".join(f"({steps[t]})" if t in steps and (i == 0 or ts[i - 1] != ".") else t for i, t in enumerate(ts))


WORDS = sorted({op[1] for op in OPERATIONS} | set(SPEC["keywords"]) | set(SPEC["reserved"]) | {"(", ")", "[", "]", ",", ".", "=>", "?", ":", "0", "1.5", "'x'", "[]"})
ODD = ["\u00a0", "\u2003", "\ufeff", "é", "😀", "\\", "'", "$", "\n", "01", "1.", "1e999", "9007199254740992", "'\\q'", "'\\u{110000}'", "'\\u{d800}'", "&", "="]
# An operand of another type, or one that is no operand.
OPERANDS = ["true", "0", "1", "2.5", "'x'", "[]", "[1]", "[1, 'x']", "['x']", "q => q", "(q => q)", "nope", "size", "if", "echo(1)", "[echo(1)]", "size()", "boom"]
OPERATORS = [op["token"] for op in SPEC["binary"]]


def damage_text(r, text):
    ts = tokens(text)
    for _ in range(r.choice([1, 1, 1, 2, 3])):
        i = r.randrange(len(ts) + 1)
        p = r.random()
        if r.random() < 0.45:  # still an expression, but with other types
            operands = [k for k, t in enumerate(ts) if t[0].isalnum() or t[0] in "'\""]
            operators = [k for k, t in enumerate(ts) if t in OPERATORS]
            if operators and p < 0.35:
                ts[r.choice(operators)] = r.choice(OPERATORS)
            elif p < 0.45 and "=>" in ts:  # a lambda whose parameter hides another name, or the other way around
                lambdas = [ts[k - 2] for k, t in enumerate(ts) if t == "=>" and k > 1]
                ts = [r.choice(["n", "x", "s", "a", "v0", "size", "Item", "not", "null"]) if t == lambdas[0] else t for t in ts] if lambdas else ts
            elif operands:
                ts[r.choice(operands)] = r.choice(OPERANDS)
        elif p < 0.05:
            del ts[i:]
        elif p < 0.25:
            del ts[i : i + r.choice([1, 1, 2])]
        elif p < 0.4:
            ts.insert(i, r.choice(WORDS))
        elif p < 0.55:
            ts[i : i + 1] = [r.choice(WORDS)]
        elif p < 0.7:
            ts.insert(i, r.choice(ODD))
        elif p < 0.8 and ts:
            i, j = r.randrange(len(ts)), r.randrange(len(ts))
            ts[i], ts[j] = ts[j], ts[i]
        else:  # a typo, for the hints
            words = [k for k, t in enumerate(ts) if len(t) > 1 and t.isidentifier()]
            if words:
                k = r.choice(words)
                c = r.randrange(len(ts[k]))
                ts[k] = ts[k][:c] + r.choice(["", "e", ts[k][c] * 2, "_"]) + ts[k][c + 1 :]
    return "".join(ts)


BAD_TYPES = ["", " ", "Int", "list", "list<>", "list<int", "list<int>>", "int = ", "int = n", "int = 1.5", "int = -1", "double = 1", "list<int> = [1, 'x']", "list<int> = []",
             "bool = !true", "string = 'a' + 'b'", "json = null", "json = 1", "Item", "Order = 1", "Itm", "list<Oder>", "intt", "in t", "int\u00a0", "list<\u2003int>",
             "list<" * 101 + "int" + ">" * 101, "list<" * 100 + "int" + ">" * 100, "fn<int, int>", "int?", "é"]
BAD_NAMES = ["if", "in", "null", "or", "1x", "é", "n", "a", "Item", "int", "size", "a b", "a-b", "", "_", "😀"]


def member(r, program, section):
    """The section and one of its names, if there are any."""
    members = program.get(section)
    return (members, r.choice(list(members))) if isinstance(members, dict) and members else (None, None)


def damage_program(r, program):
    """Breaks something other than an expression."""
    section, name = member(r, program, r.choice(["types", "inputs", "steps"]))
    outputs = program.get("outputs")
    p = r.random()
    if p < 0.12:
        if p < 0.02:
            program["jet"] = r.choice(["0.1", "1.0", "2", "", 1, None, "1 "])
            return
        program[r.choice(["step", "output", "Inputs", "zzz", "description", "type", "", "é"])] = {}
    elif p < 0.17:
        del program[r.choice(list(program))]
    elif p < 0.22:
        program[r.choice(list(program))] = r.choice([None, 1, "x", [], {}, [[]], ["a"], {"a": None}, "0.2", True])
    elif p < 0.35 and isinstance(outputs, list):
        outputs.insert(r.randint(0, len(outputs)), r.choice([*outputs, "nope", 1, "", None, "aa", ["a"]]))
    elif p < 0.5 and isinstance(program.get("steps"), dict):
        steps = program["steps"]
        ring = r.sample(list(steps), r.randint(1, len(steps))) if steps else []
        for a, b in zip(ring, ring[1:] + ring[:1]):
            steps[a] = r.choice([b, f"[{b}]", f"[1].map(q => {b})", f"if true then 1 else {b}", f"[{b}, {r.choice(ring)}]"])
    elif p < 0.62 and section:
        section[r.choice([*BAD_NAMES, name + r.choice(" _x")])] = section[name]
    elif p < 0.68 and section:
        section[name] = r.choice([None, 1, 1.5, [], {}, ["int"], True])
    elif p < 0.8:
        section, name = member(r, program, "inputs")
        if section and isinstance(section[name], str):
            section[name] = r.choice([damage_text(r, section[name]), r.choice(BAD_TYPES)])
    elif p < 0.92 and member(r, program, "types")[0]:
        section, name = member(r, program, "types")
        if isinstance(section[name], dict):
            field = r.choice([*section[name], *section[name], *BAD_NAMES])
            section[name][field] = r.choice([damage_text(r, str(section[name].get(field, "int"))), "Item", "Order", "list<Order>", 1, *BAD_TYPES])
    else:
        chain = r.randint(97, 102)
        program["types"] = r.choice([
            {"int": {}}, {"A": {}}, {"A": {"a": "B"}, "B": {"b": "A"}}, {"B": {"b": "C"}, "C": {"c": "D"}, "D": {"d": "B"}, "A": {"a": "B"}}, [], {"A": 1}, {"a b": {"x": "int"}},
            {f"R{i}": {"r": f"R{i + 1}" if i < chain else "int"} for i in range(chain + 1)}])


def damage_inputs(r, inputs):
    """Breaks one value, or leaves it out."""
    if not inputs:
        return
    parent, key = inputs, r.choice(list(inputs))
    while isinstance(parent[key], (list, dict)) and parent[key] and r.random() < 0.75:
        parent = parent[key]
        key = r.choice(list(parent)) if isinstance(parent, dict) else r.randrange(len(parent))
    if isinstance(parent, dict) and r.random() < 0.3:
        del parent[key]
        return
    parent[key] = r.choice([None, "x", 1.5, -1, True, [], {}, 1e300, -1e300, 2**63, -(2**63) - 1, 2**70, 2.0**63, 9007199254740993.0, 0.1, [None], {"x": None}, "1", ""])


def damage_json(r, text):
    """JSON text that may not be JSON any more, or says the same in an unusual way."""
    p = r.random()
    i = r.randrange(len(text) + 1)
    if p < 0.1:
        return text[:i]
    if p < 0.35:
        return text[:i] + r.choice(["", *'{}[],:"\\ 0-.eEtf/', "null", "NaN", "Infinity", "\ufeff", "\u00a0", "\x01", "\\x", "\\u12", "\\u0000", "/**/", "'"]) + text[i + r.randint(0, 1) :]
    if p < 0.45:
        return r.choice(["\ufeff" + text, text + " ", " " + text, text + "x", text + "{}", "", " ", "null", "[]", "1", '"x"', "true", "[" * 600 + "]" * 600, "[" * 600, text.replace('"', "'"), "\u2003" + text])
    if p < 0.6:  # a number written in another way
        numbers = list(re.finditer(r"(?<=[:\[,] )-?\d+(\.\d+)?(e[-+]?\d+)?(?=[,\]}])", text))
        if numbers:
            m = r.choice(numbers)
            other = r.choice(["01", "-", "-0", "1.", ".5", "+1", "1e5", "1E+2", "1e", "1e999", "-1e999", "1e-999", "0x10", "1" * 400, "0." + "1" * 400, "1_0", "2.50", "1e2.0", m[0] + "e0", m[0] + ".0"])
            return text[: m.start()] + other + text[m.end() :]
    if p < 0.75:  # a character of a string as an escape
        letters = [m.start() for m in re.finditer(r'(?<!\\)[a-zA-Z](?=[^"\\]*")', text)]
        if letters:
            i = r.choice(letters)
            return text[:i] + r.choice(["\\u%04x", "\\u%04X", "\\U%04x", "\\u{%x}"]) % ord(text[i]) + text[i + 1 :]
    members = list(re.finditer(r'"(\w+)": ("[^"\\]*"|-?\d+|true|null)', text))
    if members:  # a key twice, with the same value or another
        m = r.choice(members)
        return text[: m.end()] + ", " + r.choice([m[0], f'"{m[1]}": "int"', f'"{m[1]}": 1', f'"{r.choice(members)[1]}": {m[2]}']) + text[m.end() :]
    return text


def nested(r, text):
    """Around the nesting limit, where one level more or less decides if a rule loads."""
    n = SPEC["limits"]["max_depth"] + r.randint(-4, 2)
    return r.choice([lambda: "(" * n + text + ")" * n, lambda: "-" * n + "1", lambda: " + ".join(["1"] * n), lambda: "!" * n + "true",
                     lambda: "[" * n + "1" + "]" * n, lambda: "if true then 1 else " * n + "2", lambda: "'a'" + ".trim()" * n,
                     lambda: "[1]" + ".map(q => q)" * n])()


def deep_list(r):
    """A step that puts a list as deep as types may be in one more list."""
    n = SPEC["limits"]["max_depth"] - r.randint(0, 2)
    step = r.choice(["[n]", "[[n]]", "n + [n]", "[1].map(q => n)", "[n].first()", "if true then n else [n]"])
    return {"jet": "1", "inputs": {"n": "list<" * n + "int" + ">" * n + " = []"}, "steps": {"a": step}, "outputs": ["a"]}, {}


def deep_input(r):
    """A record that holds itself, as deep as data may be, or a level more or less."""
    n = SPEC["limits"]["max_depth"] // 2 + r.randint(-1, 1)
    node = r.choice([{"next": []}, {"next": [None]}, {"next": 1}, {}])
    for _ in range(n):
        node = {"next": [node]}
    return {"jet": "1", "types": {"Node": {"next": "list<Node>"}}, "inputs": {"n": "Node"}, "steps": {"a": "n.next.size()"}, "outputs": ["a"]}, {"n": node}


def make(r):
    """(program, inputs) of a valid rule, as JSON text. Now and then there is no way to make one, and it doesn't load."""
    rule = Rule(r)
    return text_of(rule.program(twins=r.random() < 0.4), rule.inputs)


def make_broken(r):
    """(program, inputs) as JSON text, with something wrong in the rule or in the inputs."""
    rule = Rule(r)
    program, inputs = json.loads(json.dumps([rule.program(), rule.inputs]))  # nothing shared between its parts
    p = r.random()
    if p < 0.5:
        steps = program["steps"]
        for name in r.sample(list(steps), min(len(steps), r.choice([1, 1, 1, 2, 3]))):
            steps[name] = damage_text(r, steps[name])
    if 0.45 < p < 0.7:
        for _ in range(r.choice([1, 1, 2, 3])):
            if program:
                damage_program(r, program)
    elif 0.7 <= p < 0.73:
        name = r.choice(list(program["steps"]))
        program["steps"][name] = nested(r, program["steps"][name])
    elif 0.73 <= p < 0.74:
        program, inputs = r.choice([deep_input, deep_list])(r)
    elif 0.74 <= p < 0.88:
        for _ in range(r.choice([1, 1, 2])):
            damage_inputs(r, inputs)
    program, inputs = text_of(program, inputs)
    if p >= 0.94:
        inputs = damage_json(r, inputs)
    elif p >= 0.88:
        program = damage_json(r, program)
    return program, inputs


def text_of(program, inputs):
    """A case is the rule and the inputs, both as JSON text."""
    return json.dumps(program, ensure_ascii=False), json.dumps(inputs, ensure_ascii=False)
