# Python implementations of every Jet operator and method.
#
# Each function tagged `# jet:op <id>` implements the overload with that id
# in spec/jet.spec.json. The generator checks that every overload has exactly
# one tagged function and calls it with the arguments in signature order:
#
#   bool -> bool   int -> int   double -> float (ints are converted first)
#   string -> str   list<T> -> list   record -> dict
#   json -> any JSON value (None, bool, int, float, str, list, dict)
#   lazy right-hand side -> a function returning the value
#   fn<T, R> -> a function taking one element
#
# Untagged helpers are fine. Everything here is private to the runtime: the
# generator places this file inside a function, so names such as `map`, `all`
# or `any` defined here shadow the Python built-ins only inside this file.
# Don't call those built-ins here; write the loop.
# jet:ide-only:begin
import math
import re

from support import JetMissing, fail, fail_missing
# jet:ide-only:end

# ---------------------------------------------------------------- helpers

INT_MAX = 2**63 - 1
INT_MIN = -(2**63)
MAX_EXACT = 2**53 - 1  # ints are exact only up to 2^53 on every runtime (JS numbers are doubles)
NAN = float("nan")
INF = float("inf")


def check_int(v):
    """ints are 64-bit; anything beyond is an overflow."""
    if v > INT_MAX or v < INT_MIN:
        fail("integer overflow")
    return v


def member(x, xs):
    # Not `x in xs`: that matches by identity first, so a NaN would be found.
    for y in xs:
        if y == x:
            return True
    return False


# ---------------------------------------------------------------- logic

# jet:op logical_or
def logical_or(a, b): return a or b()
# jet:op logical_and
def logical_and(a, b): return a and b()
# jet:op logical_not
def logical_not(a): return not a

# ---------------------------------------------------------------- equality and order

# jet:op eq_bool
def eq_bool(a, b): return a == b
# jet:op eq_int
def eq_int(a, b): return a == b
# jet:op eq_double
def eq_double(a, b): return a == b
# jet:op eq_string
def eq_string(a, b): return a == b

# jet:op ne_bool
def ne_bool(a, b): return a != b
# jet:op ne_int
def ne_int(a, b): return a != b
# jet:op ne_double
def ne_double(a, b): return a != b
# jet:op ne_string
def ne_string(a, b): return a != b

# Python compares str by code point, as the spec requires.
# jet:op lt_int
def lt_int(a, b): return a < b
# jet:op lt_double
def lt_double(a, b): return a < b
# jet:op lt_string
def lt_string(a, b): return a < b

# jet:op le_int
def le_int(a, b): return a <= b
# jet:op le_double
def le_double(a, b): return a <= b
# jet:op le_string
def le_string(a, b): return a <= b

# jet:op gt_int
def gt_int(a, b): return a > b
# jet:op gt_double
def gt_double(a, b): return a > b
# jet:op gt_string
def gt_string(a, b): return a > b

# jet:op ge_int
def ge_int(a, b): return a >= b
# jet:op ge_double
def ge_double(a, b): return a >= b
# jet:op ge_string
def ge_string(a, b): return a >= b

# jet:op in_bool
def in_bool(x, xs): return member(x, xs)
# jet:op in_int
def in_int(x, xs): return member(x, xs)
# jet:op in_double
def in_double(x, xs): return member(x, xs)
# jet:op in_string
def in_string(x, xs): return member(x, xs)

# ---------------------------------------------------------------- arithmetic

# jet:op add_int
def add_int(a, b): return check_int(a + b)
# jet:op add_double
def add_double(a, b): return a + b
# jet:op concat_string
def concat_string(a, b): return a + b
# jet:op concat_list
def concat_list(a, b): return a + b

# jet:op sub_int
def sub_int(a, b): return check_int(a - b)
# jet:op sub_double
def sub_double(a, b): return a - b

# jet:op mul_int
def mul_int(a, b): return check_int(a * b)
# jet:op mul_double
def mul_double(a, b): return a * b


def trunc_div(a, b):
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q


# jet:op div_int
def div_int(a, b):
    if b == 0:
        fail("division by zero")
    return check_int(trunc_div(a, b))


# jet:op div_double
def div_double(a, b):
    # IEEE division: x / 0 is +-inf, 0 / 0 is nan (Python would raise).
    if b == 0:
        if a == 0 or math.isnan(a):
            return NAN
        return math.copysign(INF, a) * math.copysign(1.0, b)
    return a / b


# jet:op mod_int
def mod_int(a, b):
    if b == 0:
        fail("modulo by zero")
    return a - b * trunc_div(a, b)  # sign follows a (Python's % follows b)


# jet:op mod_double
def mod_double(a, b):
    try:
        return math.fmod(a, b)
    except ValueError:  # x % 0, inf % x
        return NAN


# jet:op neg_int
def neg_int(a): return check_int(-a)
# jet:op neg_double
def neg_double(a): return -a

# ---------------------------------------------------------------- lists


# jet:op index
def index(xs, i):
    if i < 0 or i >= len(xs):
        fail(f"index {i} out of range for list of size {len(xs)}")
    return xs[i]


# jet:op size
def size(xs): return len(xs)


# jet:op sum_int
def sum_int(xs):
    s = 0
    for x in xs:
        s = check_int(s + x)
    return s


# jet:op sum_double
def sum_double(xs):
    s = 0.0
    for x in xs:  # plain left-to-right addition, like every other runtime (not math.fsum)
        s += x
    return s


# jet:op map
def map(xs, f): return [f(x) for x in xs]
# jet:op filter
def filter(xs, f): return [x for x in xs if f(x)]


# jet:op all
def all(xs, f):
    for x in xs:
        if not f(x):
            return False
    return True


# jet:op any
def any(xs, f):
    for x in xs:
        if f(x):
            return True
    return False


# ---------------------------------------------------------------- list helpers

def non_empty(xs, what):
    if not xs:
        fail(f"{what}: empty list")
    return xs


def count_ok(n, what):
    if n < 0:
        fail(f"{what}: negative count {n}")
    return n


def ascending(x):
    """Sort key: numbers ascending with NaN last, strings by code point."""
    if isinstance(x, float) and math.isnan(x):
        return (1, 0)
    return (0, x)


def unique(xs):
    out, seen, nan = [], set(), False
    for x in xs:
        if isinstance(x, float) and math.isnan(x):
            if not nan:
                nan = True
                out.append(x)
        elif x not in seen:
            seen.add(x)
            out.append(x)
    return out


def extreme(xs, what, smaller):
    m = non_empty(xs, what)[0]
    for x in xs:
        if math.isnan(m) or math.isnan(x):
            return NAN
        if (x < m) if smaller else (x > m):
            m = x
    return m


# jet:op count
def count(xs, f):
    n = 0
    for x in xs:
        if f(x):
            n += 1
    return n


# jet:op first
def first(xs): return non_empty(xs, "first()")[0]
# jet:op last
def last(xs): return non_empty(xs, "last()")[-1]
# jet:op reverse
def reverse(xs): return xs[::-1]
# jet:op take
def take(xs, n): return xs[:count_ok(n, "take()")]
# jet:op skip
def skip(xs, n): return xs[count_ok(n, "skip()"):]

# jet:op sort_int
def sort_int(xs): return sorted(xs)
# jet:op sort_double
def sort_double(xs): return sorted(xs, key=ascending)
# jet:op sort_string
def sort_string(xs): return sorted(xs)


# jet:op sort_by
def sort_by(xs, f):
    keyed = [(f(x), x) for x in xs]
    keyed.sort(key=lambda kx: ascending(kx[0]))  # list.sort is stable
    return [x for _, x in keyed]


# jet:op distinct_bool
def distinct_bool(xs): return unique(xs)
# jet:op distinct_int
def distinct_int(xs): return unique(xs)
# jet:op distinct_double
def distinct_double(xs): return unique(xs)
# jet:op distinct_string
def distinct_string(xs): return unique(xs)


# jet:op avg_int
def avg_int(xs): return sum_int(non_empty(xs, "avg()")) / len(xs)
# jet:op avg_double
def avg_double(xs): return sum_double(non_empty(xs, "avg()")) / len(xs)

# jet:op min_list_int
def min_list_int(xs): return extreme(xs, "min()", True)
# jet:op min_list_double
def min_list_double(xs): return extreme(xs, "min()", True)
# jet:op max_list_int
def max_list_int(xs): return extreme(xs, "max()", False)
# jet:op max_list_double
def max_list_double(xs): return extreme(xs, "max()", False)

# jet:op join
def join(xs, sep): return sep.join(xs)

# ---------------------------------------------------------------- strings
# Python strings are sequences of code points, which is what Jet counts.

UPPER = str.maketrans("abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ")
LOWER = str.maketrans("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz")
SPACE = " \t\n\r\f\v"

# jet:op length
def length(s): return len(s)
# jet:op upper
def upper(s): return s.translate(UPPER)  # ASCII only, like every runtime
# jet:op lower
def lower(s): return s.translate(LOWER)
# jet:op trim
def trim(s): return s.strip(SPACE)
# jet:op contains
def contains(s, part): return part in s
# jet:op starts_with
def starts_with(s, prefix): return s.startswith(prefix)
# jet:op ends_with
def ends_with(s, suffix): return s.endswith(suffix)
# jet:op index_of
def index_of(s, part): return s.find(part)


# jet:op substring_from
def substring_from(s, start): return substring(s, start, len(s))


# jet:op substring
def substring(s, start, end):
    if start < 0 or end > len(s) or start > end:
        fail(f"substring({start}, {end}) out of range for a string of length {len(s)}")
    return s[start:end]


# jet:op replace
def replace(s, old, new):
    if old == "":
        fail("replace(): empty search string")
    return s.replace(old, new)


# jet:op split
def split(s, sep): return list(s) if sep == "" else s.split(sep)

# ---------------------------------------------------------------- dates
# Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
# calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.
# Python's // and % round toward negative infinity, which is what these formulas need.

DAY = 86400
MIN_TIME = -62167219200  # 0000-01-01T00:00:00Z
MAX_TIME = 253402300799  # 9999-12-31T23:59:59Z


def is_leap(y): return y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)


def month_days(y, m): return (31, 29 if is_leap(y) else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)[m - 1]


def days_from_civil(y, m, d):
    y -= 1 if m <= 2 else 0
    era = y // 400
    yoe = y - era * 400
    doy = (153 * (m + (-3 if m > 2 else 9)) + 2) // 5 + d - 1
    doe = yoe * 365 + yoe // 4 - yoe // 100 + doy
    return era * 146097 + doe - 719468


def civil_from_days(z):
    z += 719468
    era = z // 146097
    doe = z - era * 146097
    yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
    doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
    mp = (5 * doy + 2) // 153
    d = doy - (153 * mp + 2) // 5 + 1
    m = mp + 3 if mp < 10 else mp - 9
    return yoe + era * 400 + (1 if m <= 2 else 0), m, d


def civil(t, what):
    if t < MIN_TIME or t > MAX_TIME:
        fail(f"{what}: time {t} is outside years 0000-9999")
    return civil_from_days(t // DAY)


ISO = re.compile(r"(\d{4})-(\d{2})-(\d{2})(?:[T ](\d{2}):(\d{2})(?::(\d{2})(?:\.\d+)?)?(Z|[+-]\d{2}:\d{2})?)?", re.ASCII)


# jet:op time_of_string
def time_of_string(s):
    m = ISO.fullmatch(s)

    def bad():
        fail(f"time('{s}'): not an ISO 8601 date such as 2026-12-18 or 2026-12-18T09:30:00Z")

    if not m:
        bad()
    y, mo, d, h, mi, sec = (int(x) if x is not None else 0 for x in m.groups()[:6])
    if mo < 1 or mo > 12 or d < 1 or d > month_days(y, mo) or h > 23 or mi > 59 or sec > 59:
        bad()
    offset = 0
    zone = m.group(7)
    if zone and zone != "Z":
        oh, om = int(zone[1:3]), int(zone[4:6])
        if oh > 23 or om > 59:
            bad()
        offset = (-1 if zone[0] == "-" else 1) * (oh * 3600 + om * 60)
    return days_from_civil(y, mo, d) * DAY + h * 3600 + mi * 60 + sec - offset


# jet:op date_of_time
def date_of_time(t):
    y, m, d = civil(t, "date()")
    return f"{y:04d}-{m:02d}-{d:02d}"


# jet:op datetime_of_time
def datetime_of_time(t):
    s = t % DAY
    return f"{date_of_time(t)}T{s // 3600:02d}:{s // 60 % 60:02d}:{s % 60:02d}Z"


# jet:op year
def year(t): return civil(t, "year()")[0]
# jet:op month
def month(t): return civil(t, "month()")[1]
# jet:op day
def day(t): return civil(t, "day()")[2]
# jet:op hour
def hour(t): return t % DAY // 3600
# jet:op minute
def minute(t): return t % 3600 // 60
# jet:op second
def second(t): return t % 60
# jet:op weekday
def weekday(t): return (t // DAY + 3) % 7 + 1  # 1970-01-01 was a Thursday
# jet:op add_days
def add_days(t, n): return check_int(t + check_int(n * DAY))


# jet:op add_months
def add_months(t, n):
    y, m, d = civil(t, "add_months()")
    total = y * 12 + (m - 1) + n
    ny, nm = total // 12, total % 12 + 1
    if ny < 0 or ny > 9999:
        fail("add_months(): result is outside years 0000-9999")
    return days_from_civil(ny, nm, min(d, month_days(ny, nm))) * DAY + t % DAY


# jet:op days_between
def days_between(a, b): return b // DAY - a // DAY

# ---------------------------------------------------------------- json


def kind(j):
    if j is None:
        return "null"
    if isinstance(j, bool):
        return "boolean"
    if isinstance(j, (int, float)):
        return "number"
    if isinstance(j, str):
        return "string"
    return "array" if isinstance(j, list) else "object"


# jet:op json_at
def json_at(j, i):
    if j is None:
        fail_missing(f"json [{i}]: got null")
    if not isinstance(j, list):
        fail(f"json [{i}]: expected an array, got {kind(j)}")
    if i < 0 or i >= len(j):
        fail_missing(f"index {i} out of range for list of size {len(j)}")
    return j[i]


# jet:op json_key
def json_key(j, k):
    if j is None:
        fail_missing(f"json .{k}: got null")
    if not isinstance(j, dict):
        fail(f"json .{k}: expected an object, got {kind(j)}")
    if k not in j:
        fail_missing(f"json has no key '{k}'")
    return j[k]


# jet:op size_json
def size_json(j):
    if isinstance(j, (list, dict)):
        return len(j)
    fail(f"json size(): expected an array or object, got {kind(j)}")


# jet:op json_get
def json_get(j, k):
    if not isinstance(j, dict):
        fail(f"json get('{k}'): expected an object, got {kind(j)}")
    return j.get(k)


# jet:op json_has
def json_has(j, k): return isinstance(j, dict) and k in j


# jet:op json_keys
def json_keys(j):
    if not isinstance(j, dict):
        fail(f"json keys(): expected an object, got {kind(j)}")
    return sorted(j)


# jet:op json_is_null
def json_is_null(j): return j is None


# jet:op json_as_bool
def json_as_bool(j):
    if not isinstance(j, bool):
        fail(f"json as_bool(): got {kind(j)}")
    return j


# jet:op json_as_int
def json_as_int(j):
    if isinstance(j, int) and not isinstance(j, bool) and INT_MIN <= j <= INT_MAX:
        return j
    if isinstance(j, float) and math.isfinite(j) and j.is_integer() and INT_MIN <= j <= INT_MAX:
        return int(j)  # whole numbers such as 3.0
    fail(f"json as_int(): got {j if isinstance(j, (int, float)) and not isinstance(j, bool) else kind(j)}")


# jet:op json_as_double
def json_as_double(j):
    if not isinstance(j, (int, float)) or isinstance(j, bool):
        fail(f"json as_double(): got {kind(j)}")
    return float(j)


# jet:op json_as_string
def json_as_string(j):
    if not isinstance(j, str):
        fail(f"json as_string(): got {kind(j)}")
    return j


# jet:op json_as_list
def json_as_list(j):
    if not isinstance(j, list):
        fail(f"json as_list(): got {kind(j)}")
    return j

# ---------------------------------------------------------------- ?? (fallback)


ABSENT = object()


def present(left):
    """The left json value, or ABSENT if it is null or missing (JetMissing from a json access)."""
    try:
        v = left()
    except JetMissing:
        return ABSENT
    return ABSENT if v is None else v


# jet:op coalesce_json
def coalesce_json(left, right):
    v = present(left)
    return right() if v is ABSENT else v


# jet:op coalesce_bool
def coalesce_bool(left, right):
    v = present(left)
    return right() if v is ABSENT else json_as_bool(v)


# jet:op coalesce_int
def coalesce_int(left, right):
    v = present(left)
    return right() if v is ABSENT else json_as_int(v)


# jet:op coalesce_double
def coalesce_double(left, right):
    v = present(left)
    return right() if v is ABSENT else json_as_double(v)


# jet:op coalesce_string
def coalesce_string(left, right):
    v = present(left)
    return right() if v is ABSENT else json_as_string(v)

# ---------------------------------------------------------------- math


def to_int(d, what, whole):
    """A double that must become an int: finite and within the exact int range."""
    if not math.isfinite(d) or abs(d) > MAX_EXACT:
        fail(f"{what}: {string_of_number(d)} is out of range for int")
    return int(whole(d))


def round_half_away(x):
    """Round half away from zero: round(2.5) = 3, round(-2.5) = -3 (Python's round() goes to even)."""
    if not math.isfinite(x):
        return x
    a = abs(x)
    r = math.floor(a)
    if a - r >= 0.5:
        r += 1
    return math.copysign(float(r), x)


def min2(a, b):
    if math.isnan(a) or math.isnan(b):
        return NAN
    return b if b < a else a


def max2(a, b):
    if math.isnan(a) or math.isnan(b):
        return NAN
    return b if b > a else a


# jet:op abs_int
def abs_int(a): return check_int(abs(a))
# jet:op abs_double
def abs_double(a): return abs(a)

# jet:op min_int
def min_int(a, b): return min2(a, b)
# jet:op min_double
def min_double(a, b): return min2(a, b)
# jet:op max_int
def max_int(a, b): return max2(a, b)
# jet:op max_double
def max_double(a, b): return max2(a, b)


# jet:op clamp_int
def clamp_int(x, lo, hi):
    if lo > hi:
        fail(f"clamp: lo ({lo}) is greater than hi ({hi})")
    return min2(max2(x, lo), hi)


# jet:op clamp_double
def clamp_double(x, lo, hi):
    if lo > hi:
        fail(f"clamp: lo ({string_of_number(lo)}) is greater than hi ({string_of_number(hi)})")
    return min2(max2(x, lo), hi)


# jet:op floor_to_int
def floor_to_int(x): return to_int(x, "floor", math.floor)
# jet:op ceil_to_int
def ceil_to_int(x): return to_int(x, "ceil", math.ceil)
# jet:op round_to_int
def round_to_int(x): return to_int(round_half_away(x), "round", int)


# jet:op round_digits
def round_digits(x, n):
    if n < -15 or n > 15:
        fail(f"round: {n} decimal places is out of range (-15..15)")
    f = 10.0 ** abs(n)
    r = round_half_away(x * f) / f if n >= 0 else round_half_away(x / f) * f
    return 0.0 if r == 0 else r


# jet:op pow_int
def pow_int(a, b):
    if b < 0:
        fail(f"pow: negative exponent {b} for int; use a double, e.g. pow({a}.0, {b})")
    r, base, e = 1, a, b
    while e > 0:
        if e % 2 == 1:
            r = check_int(r * base)
        if e > 1:
            base = check_int(base * base)
        e //= 2
    return r


def odd_whole(b):
    return math.isfinite(b) and b.is_integer() and int(b) % 2 == 1


# jet:op pow_double
def pow_double(a, b):
    # IEEE pow as in JavaScript: overflow gives inf and invalid gives nan (Python would raise).
    if math.isnan(b) or (abs(a) == 1 and math.isinf(b)):
        return NAN
    try:
        return math.pow(a, b)
    except OverflowError:
        return -INF if a < 0 and odd_whole(b) else INF
    except ValueError:
        if a == 0:  # 0 to a negative power
            return math.copysign(INF, a) if odd_whole(b) else INF
        return NAN


# jet:op sqrt_double
def sqrt_double(a):
    if a < 0:
        fail(f"sqrt of negative number {string_of_number(a)}")
    return math.sqrt(a)

# ---------------------------------------------------------------- conversions


INT_TEXT = re.compile(r"[+-]?[0-9]+", re.ASCII)
DOUBLE_TEXT = re.compile(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", re.ASCII)


def string_of_number(d):
    """Shortest text that reads back exactly, formatted like JavaScript (3.0 -> '3', 1e21 -> '1e+21')."""
    if math.isnan(d):
        return "NaN"
    if math.isinf(d):
        return "Infinity" if d > 0 else "-Infinity"
    if d == 0:
        return "0"
    text = repr(float(d))  # shortest round-trip digits, e.g. '1.5e-07' or '123.0'
    sign = "-" if text[0] == "-" else ""
    text = text.lstrip("-")
    mantissa, _, exp = text.partition("e")
    whole, _, frac = mantissa.partition(".")
    digits = whole + frac
    n = len(whole) + int(exp or 0)  # value = 0.digits * 10^n
    stripped = digits.lstrip("0")
    n -= len(digits) - len(stripped)
    digits = stripped.rstrip("0")
    k = len(digits)
    if k <= n <= 21:
        out = digits + "0" * (n - k)
    elif 0 < n <= 21:
        out = digits[:n] + "." + digits[n:]
    elif -6 < n <= 0:
        out = "0." + "0" * (-n) + digits
    else:
        e = n - 1
        out = digits[0] + ("." + digits[1:] if k > 1 else "") + ("e+" if e >= 0 else "e-") + str(abs(e))
    return sign + out


# jet:op int_of_int
def int_of_int(a): return a
# jet:op int_of_double
def int_of_double(d): return to_int(d, "int", math.trunc)


# jet:op int_of_string
def int_of_string(s):
    if not INT_TEXT.fullmatch(s):
        fail(f"int: '{s}' is not an integer")
    v = int(s)
    if abs(v) > MAX_EXACT:
        fail(f"int: '{s}' is out of range")
    return v


# jet:op double_of_double
def double_of_double(d): return d


# jet:op double_of_string
def double_of_string(s):
    if not DOUBLE_TEXT.fullmatch(s):
        fail(f"double: '{s}' is not a number")
    v = float(s)
    if not math.isfinite(v):
        fail(f"double: '{s}' is out of range")
    return v


# jet:op string_of_bool
def string_of_bool(b): return "true" if b else "false"
# jet:op string_of_int
def string_of_int(i): return str(i)


# jet:op string_of_double
def string_of_double(d):
    if not math.isfinite(d):
        fail(f"string: cannot convert {string_of_number(d)} to string")
    return string_of_number(d)


# jet:op string_of_string
def string_of_string(s): return s
