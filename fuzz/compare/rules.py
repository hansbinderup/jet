"""Makes random rules with inputs for compare.py. Most are valid, so they get past the type checker and
into the operators; a few are damaged on purpose, to compare the problems the runtimes report.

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
    """One random rule. `self.program` and `self.inputs` are what compare.py runs."""

    def __init__(self, r):
        self.r = r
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
        if self.inputs and r.random() < 0.04:
            self.damage_input()

        self.json = [p for name, t in declared.items() if t == "json" and name in self.inputs for p in json_paths(name, self.inputs[name])]

        steps = {}
        for name in ["a", "b", "c", "d"][: r.choice([1, 1, 2, 2, 3, 4])]:
            t = self.type(scope.values())
            steps[name] = self.space(self.expr(t, r.randint(1, 5), scope)[0])
            scope[name] = t
            # JSON has no NaN and infinity, so outputs can't tell them apart.
            if t == "double" and r.random() < 0.5:
                steps[name + "_kind"] = f"if {name} != {name} then 'nan' else if {name} - {name} != 0.0 then 'infinite' else 'finite'"
        outputs = list(steps)
        if r.random() < 0.3:
            items = list(steps.items())
            r.shuffle(items)
            steps = dict(items)
        if r.random() < 0.3:
            outputs.append(r.choice(list(declared)))
        self.program = {"jet": "0.1"}
        if self.records:
            self.program["types"] = self.records
        self.program |= {"inputs": declared, "steps": steps, "outputs": outputs}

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

    def damage_input(self):
        r = self.r
        name = r.choice(list(self.inputs))
        if r.random() < 0.3:
            del self.inputs[name]
            return
        parent, key = self.inputs, name
        while isinstance(parent[key], (list, dict)) and parent[key] and r.random() < 0.7:
            parent = parent[key]
            key = r.choice(list(parent)) if isinstance(parent, dict) else r.randrange(len(parent))
        parent[key] = r.choice([None, "x", 1.5, -1, True, [], {}, 1e300])

    # ---- expressions: each function returns (text, precedence)

    def paren(self, e, least):
        """The expression where one that binds at least that tightly is needed, sometimes in parentheses anyway."""
        text, prec = e
        return f"({text})" if prec < least or self.r.random() < 0.04 else text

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
            if r.random() < 0.6:
                return f"if {c[0]} then {a[0]} else {b[0]}", 0
            return f"{self.paren(c, 1)} ? {a[0]} : {b[0]}", 0
        if t.startswith("list<") and r.random() < 0.2:
            return "[" + ", ".join(self.expr(t[5:-1], depth - 1, scope)[0] for _ in range(r.randint(1, 3))) + "]", POSTFIX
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
                args.append((f"{param} => {body[0]}", 0))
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
        if r.random() < 0.3:
            return f"{name}({', '.join(a[0] for a in args)})", POSTFIX
        receiver = self.paren(args[0], POSTFIX)
        if receiver[0].isdigit() and r.random() < 0.9:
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


WORDS = sorted({op[1] for op in OPERATIONS} | set(SPEC["keywords"]) | {"(", ")", "[", "]", ",", ".", "=>", "?", ":", "0", "1.5", "'x'", "[]"})
ODD = ["\u00a0", "\u2003", "\ufeff", "é", "😀", "\\", "'", "$", "\n", "01", "1.", "1e999", "9007199254740992", "'\\q'", "'\\u{110000}'", "'\\u{d800}'", "&", "="]


def damage_text(r, text):
    ts = tokens(text)
    for _ in range(r.choice([1, 1, 1, 2, 3])):
        i = r.randrange(len(ts) + 1)
        p = r.random()
        if p < 0.25:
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


def damage_program(r, program):
    """Breaks something other than an expression."""
    p = r.random()
    if p < 0.15:
        program[r.choice(["step", "output", "Inputs", "zzz", "description"])] = {}
    elif p < 0.25:
        del program[r.choice(list(program))]
    elif p < 0.35:
        program["outputs"].append(r.choice(program["outputs"] + ["nope", 1, "", None]))
    elif p < 0.55:
        name = r.choice(list(program["steps"]))
        other = r.choice(list(program["steps"]))
        program["steps"][name] = f"[{name}, {other}]"  # a cycle
        program["steps"][other] = name
    elif p < 0.65:
        program["steps"][r.choice(["if", "1x", "é", "n", "Item", "size", ""])] = r.choice(["1", 1, None, [], {}])
    elif p < 0.8:
        name = r.choice(list(program["inputs"]))
        program["inputs"][name] = damage_text(r, program["inputs"][name])
    elif program.get("types"):
        record = program["types"][r.choice(list(program["types"]))]
        field = r.choice(list(record))
        record[field] = r.choice([damage_text(r, record[field]), "Item", "Order", "list<Order>", 1, "list<" * 101 + "int" + ">" * 101])
    else:
        program["types"] = r.choice([{"int": {}}, {"A": {}}, {"A": {"a": "B"}, "B": {"b": "A"}}, [], {"A": 1}, {"a b": {"x": "int"}}])


def nested(r, text):
    """Around the nesting limit, where one level more or less decides if a rule loads."""
    n = SPEC["limits"]["max_depth"] + r.randint(-4, 2)
    return r.choice([lambda: "(" * n + text + ")" * n, lambda: "-" * n + "1", lambda: " + ".join(["1"] * n), lambda: "!" * n + "true",
                     lambda: "[" * n + "1" + "]" * n, lambda: "if true then 1 else " * n + "2", lambda: "'a'" + ".trim()" * n,
                     lambda: "[1]" + ".map(q => q)" * n])()


def make(r):
    """(program, inputs), as values that compare.py writes as JSON."""
    rule = Rule(r)
    program = rule.program
    p = r.random()
    if p < 0.12:
        name = r.choice(list(program["steps"]))
        program["steps"][name] = damage_text(r, program["steps"][name])
    elif p < 0.15:
        damage_program(r, program)
    elif p < 0.155:
        name = r.choice(list(program["steps"]))
        program["steps"][name] = nested(r, program["steps"][name])
    return program, rule.inputs
