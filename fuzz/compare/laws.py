"""Facts that must hold for every rule, for compare.py. Comparing the runtimes can't find a bug they all
have; this can, because it says what the answer is without asking a runtime.

A rule that has something to check says so in the names of its steps, so a saved or shrunk rule is
checked the same way:

    law_<overload>   that overload of spec/jet.spec.json applied to arg1, arg2, ... Its answer must be
                     what MODELS says. For one that takes a lambda, `seen` has the lambda's result for
                     each element. Every overload needs a model, written from SPEC.md and not from a
                     runtime.
    law_<name>       a law in LAWS, for what is not one operator: laziness and `??` on a path
    twin_<step>      the step written in another way, which must give the same: every operand in
                     parentheses, if for ?:, f(x) for x.f(), and the steps it uses written out

arg1, ... are inputs or steps, and are outputs too, so what they were is known.
"""
import datetime
import math
import re
from fractions import Fraction

from rules import CLOCK, HOST, KEYED, NUMBERS, OPERATIONS, POSTFIX, SMALL, STRINGS, TIMES, JSON_KINDS, Rule, fill, split_types, text_of

INT_MIN, INT_MAX = -(2**63), 2**63 - 1
EXACT = 2**53
DAY = 86400
ANY = object()  # SPEC.md leaves the answer open


class Fails(Exception):
    """Evaluating must fail, with an error that contains this."""


class Near:
    """A double that SPEC.md doesn't define to the last digit."""

    def __init__(self, value, tolerance=1e-13):
        self.value, self.tolerance = value, tolerance


def need(ok, why):
    if not ok:
        raise Fails(why)


# ---------------------------------------------------------------- what each overload gives

def int64(v):
    need(INT_MIN <= v <= INT_MAX, "integer overflow")
    return v


def whole(v):
    """A double as an int, for floor and the like."""
    if abs(v) == EXACT:
        return ANY
    need(abs(v) < EXACT, "out of range for int")
    return int(v)


def div_int(a, b):
    need(b != 0, "division by zero")
    q = abs(a) // abs(b)
    return int64(q if (a < 0) == (b < 0) else -q)


def mod_int(a, b):
    need(b != 0, "modulo by zero")
    return abs(a) % abs(b) * (-1 if a < 0 else 1)


def div_double(a, b):
    if b == 0:
        return math.nan if a == 0 else math.inf  # JSON has neither, so the sign doesn't show
    return a / b


def total(xs):
    s = 0
    for x in xs:  # not sum(), which is more exact than adding from left to right
        s += x
        if type(x) is int:
            int64(s)
    return s


def avg(xs):
    need(xs, "empty list")
    s = total(xs)
    return Near(s / len(xs))


def one_of(pick):
    def model(xs):
        need(xs, "empty list")
        return pick(xs)

    return model


def at(xs, i):
    need(0 <= i < len(xs), "out of range")
    return xs[i]


def part(pick):
    def model(xs, n):
        need(n >= 0, "negative count")
        return pick(xs, n)

    return model


def distinct(xs):
    return [x for i, x in enumerate(xs) if x not in xs[:i]]


def sort_by(xs, keys):
    if not all(map(is_finite, keys)):
        return ANY  # NaN or infinity, which JSON doesn't tell apart
    if float in map(type, keys):
        keys = [float(k) if type(k) is int else k for k in keys]
    return [xs[i] for i in sorted(range(len(xs)), key=keys.__getitem__)]


def substring(s, start, end=None):
    end = len(s) if end is None else end
    need(0 <= start <= end <= len(s), "out of range")
    return s[start:end]


def replace(s, old, new):
    need(old, "empty search string")
    return s.replace(old, new)


ASCII_UPPER = {i: i - 32 for i in range(ord("a"), ord("z") + 1)}
ASCII_LOWER = {i - 32: i for i in range(ord("a"), ord("z") + 1)}


def clamp(x, lo, hi):
    need(lo <= hi, "clamp")
    return lo if x < lo else hi if x > hi else x


def round_half_away(x):
    n = math.floor(abs(Fraction(x)) + Fraction(1, 2))
    return whole(-n if x < 0 else n)


def round_digits(x, n):
    need(-15 <= n <= 15, "decimal places")
    if abs(x) * 10.0**n >= EXACT or abs(x) >= EXACT:
        return ANY
    unit = Fraction(10) ** -n
    if abs(Fraction(x) / unit % 1 - Fraction(1, 2)) < 1e-3:
        return ANY  # x * 10^n is rounded, so which side of a half it ends up on isn't exact
    return Near(float(round(Fraction(x) / unit) * unit))


def pow_int(a, b):
    need(b >= 0, "negative exponent")
    if abs(a) > 1:
        need(b < 64, "integer overflow")
    else:
        b = min(b, 2 + b % 2)
    return int64(a**b)


def pow_double(a, b):
    if a == 0 and b < 0:
        return math.inf
    try:
        return Near(math.pow(a, b))
    except OverflowError:
        return math.inf
    except ValueError:
        return math.nan


def sqrt(x):
    need(x >= 0, "sqrt of negative")
    return math.sqrt(x)


def int_of_double(x):
    if EXACT <= abs(x) < 2**63:
        return ANY
    return whole(math.trunc(x))


def int_of_string(s):
    need(re.fullmatch(r"[+-]?[0-9]+", s), "is not an integer")
    need(abs(int(s)) < EXACT, "is out of range")
    return int(s)


def double_of_string(s):
    need(re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", s), "is not a number")
    need(math.isfinite(float(s)), "is out of range")
    return float(s)


def string_of_double(x):
    """As ECMAScript's Number::toString; Python's repr has the same digits."""
    if x == 0:
        return "0"
    mantissa, _, exponent = f"{x!r}e0".partition("e")
    exponent = int(exponent.removesuffix("e0") or 0)
    sign, mantissa = ("-", mantissa[1:]) if x < 0 else ("", mantissa)
    before, _, after = mantissa.partition(".")
    point = len(before) + exponent
    digits = before + after
    point -= len(digits) - len(digits.lstrip("0"))
    digits = digits.strip("0")
    k = len(digits)
    if k <= point <= 21:
        return sign + digits + "0" * (point - k)
    if 0 < point <= 21:
        return sign + digits[:point] + "." + digits[point:]
    if -6 < point <= 0:
        return sign + "0." + "0" * -point + digits
    return f"{sign}{digits[0]}{'.' * (k > 1)}{digits[1:]}e{point - 1:+}"


def civil(t):
    """(year, month, day) of a time. Python has no year 0, but the calendar repeats every 400 years."""
    ordinal = t // DAY + datetime.date(1970, 1, 1).toordinal()
    need(-365 <= ordinal <= datetime.date.max.toordinal(), "outside years 0000-9999")
    cycle = 400 if ordinal < 1 else 0
    d = datetime.date.fromordinal(ordinal + (146097 if cycle else 0))
    return d.year - cycle, d.month, d.day


def days_since_1970(year, month, day):
    cycle = 400 if year < 1 else 0
    try:
        d = datetime.date(year + cycle, month, day)
    except ValueError:
        raise Fails("outside years 0000-9999" if not 0 <= year <= 9999 else "not an ISO 8601 date") from None
    return d.toordinal() - (146097 if cycle else 0) - datetime.date(1970, 1, 1).toordinal()


def time_of_string(s):
    m = re.fullmatch(r"([0-9]{4})-([0-9]{2})-([0-9]{2})(?:[T ]([0-9]{2}):([0-9]{2})(?::([0-9]{2})(?:\.[0-9]+)?)?(?:Z|([+-])([0-9]{2}):([0-9]{2}))?)?", s)
    need(m, "not an ISO 8601 date")
    year, month, day, hour, minute, second = (int(x or 0) for x in m.groups()[:6])
    zone_hour, zone_minute = int(m[8] or 0), int(m[9] or 0)
    need(hour < 24 and minute < 60 and second < 60 and zone_hour < 24 and zone_minute < 60, "not an ISO 8601 date")
    zone = (zone_hour * 60 + zone_minute) * (-60 if m[7] == "-" else 60)
    return days_since_1970(year, month, day) * DAY + hour * 3600 + minute * 60 + second - zone


def date(t):
    return "%04d-%02d-%02d" % civil(t)


def add_days(t, n):
    if not INT_MIN <= n * DAY <= INT_MAX and INT_MIN <= t + n * DAY <= INT_MAX:
        return ANY
    return int64(t + n * DAY)


def add_months(t, n):
    year, month, day = civil(t)
    months = year * 12 + month - 1 + n
    year, month = months // 12, months % 12 + 1
    need(0 <= year <= 9999, "outside years 0000-9999")
    while True:  # the 31st of a shorter month is its last day
        try:
            return days_since_1970(year, month, day) * DAY + t % DAY
        except Fails:
            day -= 1


def kind_of(j):
    return "null" if j is None else {bool: "bool", int: "number", float: "number", str: "string", list: "list", dict: "object"}[type(j)]


def json_at(j, i):
    need(type(j) is list, f"json [{i}]")
    return at(j, i)


def json_key(j, key):
    need(type(j) is dict, f"json .{key}")
    need(key in j, "json has no key")
    return j[key]


def json_as(kind, method):
    def model(j):
        need(kind_of(j) == kind, f"json {method}()")
        return j

    return model


def json_as_int(j):
    need(kind_of(j) == "number" and j == math.floor(j), "json as_int()")
    if type(j) is float and abs(j) >= EXACT:
        return ANY
    return int(j)


def of_kind(*kinds):
    def check(name, pick):
        def model(j, *more):
            need(kind_of(j) in kinds, f"json {name}")
            return pick(j, *more)

        return model

    return check


def coalesce(convert):
    return lambda j, other: other if j is None else convert(j)


MODELS = {
    "coalesce_json": coalesce(lambda j: j),
    "coalesce_bool": coalesce(json_as("bool", "as_bool")),
    "coalesce_int": coalesce(json_as_int),
    "coalesce_double": coalesce(json_as("number", "as_double")),
    "coalesce_string": coalesce(json_as("string", "as_string")),
    "logical_or": lambda a, b: a or b,
    "logical_and": lambda a, b: a and b,
    "logical_not": lambda a: not a,
    "neg_int": lambda a: int64(-a),
    "neg_double": lambda a: -a,
    **{f"eq_{t}": lambda a, b: a == b for t in ("bool", "int", "double", "string")},
    **{f"ne_{t}": lambda a, b: a != b for t in ("bool", "int", "double", "string")},
    **{f"lt_{t}": lambda a, b: a < b for t in ("int", "double", "string")},  # Python compares strings by code point
    **{f"le_{t}": lambda a, b: a <= b for t in ("int", "double", "string")},
    **{f"gt_{t}": lambda a, b: a > b for t in ("int", "double", "string")},
    **{f"ge_{t}": lambda a, b: a >= b for t in ("int", "double", "string")},
    **{f"in_{t}": lambda a, xs: a in xs for t in ("bool", "int", "double", "string")},
    "add_int": lambda a, b: int64(a + b),
    "add_double": lambda a, b: a + b,
    "concat_string": lambda a, b: a + b,
    "concat_list": lambda a, b: a + b,
    "sub_int": lambda a, b: int64(a - b),
    "sub_double": lambda a, b: a - b,
    "mul_int": lambda a, b: int64(a * b),
    "mul_double": lambda a, b: a * b,
    "div_int": div_int,
    "div_double": div_double,
    "mod_int": mod_int,
    "mod_double": lambda a, b: math.fmod(a, b) if b else math.nan,
    "index": at,
    "json_at": json_at,
    "json_key": json_key,
    "size": len,
    "size_json": of_kind("list", "object")("size()", len),
    "sum_int": total,
    "sum_double": total,
    # With a lambda: the list, and the lambda's result for each element.
    "map": lambda xs, seen: seen,
    "filter": lambda xs, seen: [x for x, keep in zip(xs, seen) if keep],
    "all": lambda xs, seen: False not in seen,
    "any": lambda xs, seen: True in seen,
    "count": lambda xs, seen: seen.count(True),
    "sort_by": sort_by,
    "first": one_of(lambda xs: xs[0]),
    "last": one_of(lambda xs: xs[-1]),
    "reverse": lambda xs: xs[::-1],
    "take": part(lambda xs, n: xs[:n]),
    "skip": part(lambda xs, n: xs[n:]),
    "sort_int": sorted,
    "sort_double": sorted,
    "sort_string": sorted,
    **{f"distinct_{t}": distinct for t in ("bool", "int", "double", "string")},
    "avg_int": avg,
    "avg_double": avg,
    "join": lambda xs, sep: sep.join(xs),
    "length": len,
    "upper": lambda s: s.translate(ASCII_UPPER),
    "lower": lambda s: s.translate(ASCII_LOWER),
    "trim": lambda s: s.strip(" \t\n\r\f\v"),
    "contains": lambda s, t: t in s,
    "starts_with": lambda s, t: s.startswith(t),
    "ends_with": lambda s, t: s.endswith(t),
    "index_of": lambda s, t: s.find(t),
    "substring_from": substring,
    "substring": substring,
    "replace": replace,
    "split": lambda s, sep: s.split(sep) if sep else list(s),
    "time_of_string": time_of_string,
    "date_of_time": date,
    "datetime_of_time": lambda t: "%sT%02d:%02d:%02dZ" % (date(t), t % DAY // 3600, t % 3600 // 60, t % 60),
    "year": lambda t: civil(t)[0],
    "month": lambda t: civil(t)[1],
    "day": lambda t: civil(t)[2],
    "hour": lambda t: t % DAY // 3600,
    "minute": lambda t: t % 3600 // 60,
    "second": lambda t: t % 60,
    "weekday": lambda t: (t // DAY + 3) % 7 + 1,  # 1970 began on a Thursday
    "add_days": add_days,
    "add_months": add_months,
    "days_between": lambda a, b: b // DAY - a // DAY,
    "json_get": of_kind("object")("get(", lambda j, key: j.get(key)),
    "json_has": lambda j, key: type(j) is dict and key in j,
    "json_keys": of_kind("object")("keys()", sorted),
    "json_is_null": lambda j: j is None,
    "json_as_bool": json_as("bool", "as_bool"),
    "json_as_int": json_as_int,
    "json_as_double": json_as("number", "as_double"),
    "json_as_string": json_as("string", "as_string"),
    "json_as_list": json_as("list", "as_list"),
    "abs_int": lambda a: int64(abs(a)),
    "abs_double": abs,
    "min_int": min,
    "min_double": min,
    "min_list_int": one_of(min),
    "min_list_double": one_of(min),
    "max_int": max,
    "max_double": max,
    "max_list_int": one_of(max),
    "max_list_double": one_of(max),
    "clamp_int": clamp,
    "clamp_double": clamp,
    "floor_to_int": lambda x: whole(math.floor(x)),
    "ceil_to_int": lambda x: whole(math.ceil(x)),
    "round_to_int": round_half_away,
    "round_digits": round_digits,
    "pow_int": pow_int,
    "pow_double": pow_double,
    "sqrt_double": sqrt,
    "int_of_int": lambda a: a,
    "int_of_double": int_of_double,
    "int_of_string": int_of_string,
    "double_of_double": lambda a: a,
    "double_of_string": double_of_string,
    "string_of_bool": lambda a: "true" if a else "false",
    "string_of_int": str,
    "string_of_double": string_of_double,
    "string_of_string": lambda a: a,
}


# ---------------------------------------------------------------- laws about more than one operator

def one_over(b):
    need(b != 0, "division by zero")
    return True  # 1 / b < 9, for an int


def first_that(xs, wanted):
    for x in xs:
        if one_over(x) and (x == 1) == wanted:
            return wanted
    return not wanted


def path_or(j, other):
    """j.a[0].b ?? other: null or missing anywhere on the way gives other, another kind is an error."""
    for step in ("a", 0, "b"):
        if j is None:
            return other
        if type(step) is int:
            need(type(j) is list, "json [0]")
            j = j[step] if step < len(j) else None
        else:
            need(type(j) is dict, f"json .{step}")
            j = j.get(step)
    return other if j is None else j


LAWS = {  # name: (types of the arguments, expression, model)
    "lazy_and": (["bool", "int"], "arg1 && 1 / arg2 < 9", lambda a, b: a and one_over(b)),
    "lazy_or": (["bool", "int"], "arg1 || 1 / arg2 < 9", lambda a, b: a or one_over(b)),
    "lazy_then": (["bool", "int"], "if arg1 then 1 / arg2 < 9 else true", lambda a, b: not a or one_over(b)),
    "lazy_else": (["bool", "int"], "arg1 ? true : 1 / arg2 < 9", lambda a, b: a or one_over(b)),
    "lazy_fallback": (["json", "int"], "(arg1 ?? echo(1 / arg2 < 9)).is_null()", lambda j, b: j is None and not one_over(b)),
    "any_stops": (["list<int>"], "arg1.any(v => 1 / v == 1 && v == 1)", lambda xs: first_that(xs, True)),
    "all_stops": (["list<int>"], "arg1.all(v => 1 / v == 1 && v == 1)", lambda xs: first_that(xs, False)),
    "map_ints": (["list<int>"], "arg1.map(v => v / 2 + 1)", lambda xs: [div_int(x, 2) + 1 for x in xs]),
    "map_strings": (["list<string>", "string"], "arg1.map(v => arg2 + v)", lambda xs, s: [s + x for x in xs]),
    "mixed_keys": (["list<int>"], "arg1.sort_by(v => if v == arg1[0] then double(v) else v)", lambda xs: sort_by(xs, [float(x) for x in xs])),
    "path_fallback": (["json", "json"], "arg1.a[0].b ?? arg2", path_or),
    "branch": (["bool", "string", "string"], "if arg1 then arg2 else arg3", lambda c, a, b: a if c else b),
    "if_chain": (["bool", "bool", "string"], "arg1 ? 'a' : arg2 ? 'b' : arg3", lambda a, b, s: "a" if a else "b" if b else s),
}

BY_ID = {op[4]: op for op in OPERATIONS if op[1] not in dict(HOST)}
if BY_ID.keys() != MODELS.keys():
    raise SystemExit(f"fuzz/compare/laws.py: MODELS and spec/jet.spec.json differ on {', '.join(sorted(BY_ID.keys() ^ MODELS.keys()))}")
SAMPLED = [*MODELS, *LAWS]


def parameters(name):
    return BY_ID[name][5] if name in MODELS else LAWS[name][0]


# ---------------------------------------------------------------- making a rule

def argument(rule, name, i, t, before):
    """A value for the i-th argument, often one that fits the ones before it."""
    r = rule.r
    p = r.random()
    if t == "int" and (name in LAWS or name in SMALL and i and p < 0.8):
        size = len(before[0]) if before and isinstance(before[0], (str, list)) else 3
        return r.choice([0, 0, 1, 1, 2, 3, -1, size, size - 1, size + 1, r.randint(-20, 20)]) if name not in LAWS else r.choice([0, 0, 1, 2])
    if t == "int" and name in CLOCK and p < 0.9:
        day = r.randint(-719528, 2932896) if p < 0.6 else r.choice([-719528, 2932896, 0, -719162, -25509, 11016, 19782, 20454])
        return day * DAY + r.choice([0, 1, DAY - 1, r.randrange(DAY)]) + r.choice([0, 0, 0, -1, DAY * r.randint(-2, 2)])
    if t == "string" and name == "time_of_string":
        if p < 0.4:
            return r.choice(TIMES)
        text = "%04d-%02d-%02d" % (r.choice([0, 1900, 2000, 2024, 2026, 9999, r.randint(0, 9999)]), r.randint(1, 12) if p < 0.95 else r.randint(0, 13), r.choice([1, 28, 29, 30, 31, r.randint(0, 32)]))
        if p < 0.9:
            text += "T%02d:%02d" % (r.randint(0, 24 if p > 0.8 else 23), r.choice([0, 30, 59, 59, 60 if p > 0.8 else 1]))
            if p < 0.8:
                text += ":%02d" % r.choice([0, 7, 59, 60 if p > 0.75 else 30]) + r.choice(["", "", ".5", ".999999999", "."if p > 0.75 else ".0"])
            text += r.choice(["", "Z", "+01:00", "-11:30", "+23:59", "+24:00" if p > 0.8 else "-00:00"])
        return text
    if t == "string" and name in ("int_of_string", "double_of_string") and p < 0.9:
        if p < 0.4:
            return r.choice(NUMBERS)
        digits = "".join(r.choice("0123456789") for _ in range(r.choice([1, 3, 17, 19, 20, 40])))
        return r.choice(["", "-", "+"]) + (digits if name[0] == "i" else digits[:3] + "." + digits[3:] + r.choice(["", "", "e5", "E-7", "e+300", "e-310"]))
    if t == "string" and i and before and isinstance(before[0], str) and before[0] and p < 0.7:
        start = r.randrange(len(before[0]))  # a part of the first, so it is found
        return before[0][start : start + r.randint(1, 3)] if i == 1 and p < 0.5 else before[0][:1] if p < 0.6 else before[0][-1:]
    if t == "string" and p < 0.3:
        return "".join(r.choice(["a", "b", "aa", ",", " ", "é", "😀", "Z", "\t"]) for _ in range(r.randint(0, 12)))
    if t == "json" and name in JSON_KINDS and i == 0 and p < 0.8:
        kinds = JSON_KINDS[name]
        for _ in range(20):
            v = r.choice([rule.value("json"), rule.value(r.choice(["bool", "int", "double", "string"]))])
            if isinstance(v, kinds) and (kinds is bool or not isinstance(v, bool)):
                return v
    if t == "json" and name in ("json_is_null", "path_fallback", "lazy_fallback") or t == "json" and name.startswith("coalesce") and p > 0.9:
        b = r.choice([None, {}, {"b": 1}, {"b": None}, {"b": "x"}, [], 3])
        return r.choice([None, {}, {"a": None}, {"a": []}, {"a": [None]}, {"a": [b]}, {"a": [b, 1]}, {"a": b}, rule.value("json")])
    if t == "string" and name in KEYED and before and isinstance(before[0], dict) and before[0] and p < 0.8:
        return r.choice(list(before[0]))
    if before and p > 0.9 and t == parameters(name)[0]:
        return before[0]  # equal to the first
    if t in ("list<int>", "list<double>") and p < 0.25:  # neighbours where doubles have no room for every int
        near = [r.choice([2**53, 2**62, -(2**53)]) + r.randint(-3, 3) for _ in range(r.choice([2, 5, 30]))]
        return [float(x) if t == "list<double>" and r.random() < 0.3 else x for x in near]
    if t.startswith("list<") and p < 0.35:  # long enough for a sort to leave its simple case, with repeats
        few = [rule.value(t[5:-1], 1) for _ in range(r.choice([3, 10, 40]))]
        return [r.choice(few) for _ in range(r.choice([17, 33, 70]))]
    if name.endswith("_stops"):
        return [r.choice([1, 1, 2, 0]) for _ in range(r.randint(0, 4))]
    return rule.value(t)


def expression(name, args):
    if name in LAWS:
        return LAWS[name][1]
    kind, token = BY_ID[name][:2]
    if kind == "unary":
        return token + args[0]
    if kind == "binary":
        return f"{args[0]} {token} {args[1]}"
    if kind == "index":
        return f"{args[0]}[{args[1]}]"
    return f"{args[0]}.{token}({', '.join(args[1:])})"


def make(r):
    """(program, inputs) as JSON text, with one law to check."""
    rule = Rule(r)
    name = r.choice(SAMPLED)
    types = {v: rule.type([*rule.records, "json"], 1) for v in "TU"}
    params = [fill(p, types) if not p.startswith("fn<") else p for p in parameters(name)]
    from_steps = r.random() < 0.35
    declared, inputs, steps = {}, {}, {}
    if from_steps:
        declared, inputs = rule.declared, rule.inputs
    args, before = [], []
    for i, t in enumerate(params):
        arg = f"arg{i + 1}"
        if t.startswith("fn<"):
            takes, gives = split_types(t[3:-1])
            scope = {"v": fill(takes, types)}
            body = rule.expr(fill(r.choice(gives.split("|")), types), r.randint(1, 2), scope)[0]
            steps["seen"] = f"arg1.map(v => {body})"
            args.append(f"v => {body}")
        elif from_steps and r.random() < 0.7:
            steps[arg] = rule.expr(t, r.randint(1, 3), rule.scope, name)[0]
            # Its own type may be int, which would choose another overload.
            args.append(f"double({arg})" if t == "double" else f"{arg}.map(d => double(d))" if t == "list<double>" else arg)
        else:
            declared[arg] = t
            inputs[arg] = argument(rule, name, i, t, before)
            before.append(inputs[arg])
            args.append(arg)
    if name == "map":  # the same elements in another list
        args[0] += ".reverse().reverse()"
    steps[f"law_{name}"] = expression(name, args)
    outputs = [f"arg{i + 1}" for i, t in enumerate(params) if not t.startswith("fn<")] + list(k for k in steps if not k.startswith("arg"))
    program = {"jet": "0.1"}
    if rule.records:
        program["types"] = rule.records
    return text_of(program | {"inputs": declared, "steps": steps, "outputs": outputs}, inputs)


# ---------------------------------------------------------------- checking an answer

def frozen(program):
    """The steps that a smaller version of the rule has to keep as they are, for the law to be true."""
    steps = program["steps"]
    if any(name.startswith("twin_") for name in steps):
        return set(steps)
    return {name for name in steps if name == "seen" or name.startswith("law_")}


def is_finite(v):
    return v is not None and (type(v) is not float or math.isfinite(v))


def is_type(t, v):
    """Whether an input fits the parameter. The types that aren't checked fit anything."""
    if t.startswith("list<"):
        return isinstance(v, list) and all(is_type(t[5:-1], x) for x in v)
    if t in ("int", "double"):
        return type(v) is int and INT_MIN <= v <= INT_MAX or type(v) is float and (t == "double" or v == math.floor(v) and abs(v) < 2**63)
    return type(v) is {"bool": bool, "string": str}.get(t, type(v))


def as_type(t, v):
    """The value as the overload gets it: a double may be written as an int."""
    if t == "double":
        return float(v)
    if t == "list<double>":
        return [float(x) for x in v]
    if t == "int":
        return int(v)
    if t == "list<int>":
        return [int(x) for x in v]
    return v


def broken(program, inputs, answer, same):
    """What is wrong with the answer, as (law, explanation), or None. `same` compares two JSON values."""
    if not isinstance(program, dict) or not isinstance(program.get("steps"), dict) or not isinstance(inputs, dict):
        return None
    for step in program["steps"]:
        if step.startswith("twin_"):
            verdict = broken_twin(program, answer, step, same)
        elif step.startswith("law_") and step[4:] in SAMPLED:
            verdict = broken_law(program, inputs, answer, step, same)
        else:
            continue
        if verdict:
            return step, verdict
    return None


def broken_twin(program, answer, step, same):
    plain = step.removeprefix("twin_")
    if "problems" in answer:
        steps = {p["path"].removeprefix("steps.") for p in answer["problems"]}
        if steps in ({step}, {plain}):
            return f"{plain} and {step} are the same rule, but only one loads"
        return None
    outputs = answer.get("outputs", {})
    if plain in outputs and step in outputs and not same(outputs[plain], outputs[step]):
        return f"{plain} and {step} are the same rule, but give different answers"
    return None


def broken_law(program, inputs, answer, step, same):
    name = step[4:]
    params = parameters(name)
    names = ["seen" if p.startswith("fn<") else f"arg{i + 1}" for i, p in enumerate(params)]
    declared = program.get("inputs", {})
    known = all(n in inputs and n in declared for n in names)
    if "problems" in answer:
        return "the rule must load" if known else None
    outputs = answer.get("outputs")
    if outputs is None and not known:
        return None  # one of the arguments may have failed
    values = inputs if known else outputs
    if any(n not in values for n in names):
        return None
    if outputs:
        for n in names:
            if n in inputs and n in outputs and not same(inputs[n], outputs[n]):
                return f"the input {n} came out as another value"
    args = [values[n] for n in names]
    if any("double" in p and not all(map(is_finite, v if isinstance(v, list) else [v])) for p, v in zip(params, args)):
        return None  # JSON doesn't tell NaN and infinity apart
    if not all(is_type(p, v) for p, v in zip(params, args)):
        return None  # a smaller version of a rule
    model = MODELS[name] if name in MODELS else LAWS[name][2]
    try:
        want = model(*(as_type(p, v) for p, v in zip(params, args)))
    except Fails as e:
        if outputs is not None:
            return f"it must fail with '{e}'"
        return None if str(e) in answer["error"] else f"it must fail with '{e}', not '{answer['error']}'"
    if want is ANY:
        return None
    if outputs is None:
        return f"it must not fail; the answer is {show(want)}"
    got = outputs.get(step)
    if isinstance(want, Near):
        if type(got) in (int, float) and math.isclose(got, want.value, rel_tol=want.tolerance, abs_tol=1e-300):
            return None
        want = want.value
    return None if same(want, got) else f"the answer is {show(want)}"


def show(v):
    text = repr(v.value if isinstance(v, Near) else v)
    return text if len(text) < 300 else text[:300] + "..."
