"""Runs cases for fuzz/compare/compare.py, which explains the protocol, on the Python runtime.

With --js-ints an int ends at 2^53 - 1 instead of 2^63 - 1, as in JavaScript: what the JavaScript
runtime must agree with.
"""
import json
import math
import sys
import types
from pathlib import Path

path = Path(__file__).resolve().parents[3] / "dist" / "python" / "jet_runtime.py"
source = path.read_text(encoding="utf-8")
JS_INTS = "--js-ints" in sys.argv
if JS_INTS:
    for old, new in (("-(2**63)", "-(2**53 - 1)"), ("2**63 - 1", "2**53 - 1")):
        if source.count(old) != 2:
            sys.exit(f"{path}: expected '{old}' twice, for the operators and for inputs")
        source = source.replace(old, new)
    # -(2^53 - 1) is exact as a double, unlike -2^63.
    source = source.replace("INT_MIN < ", "INT_MIN <= ")
jet = types.ModuleType("jet_runtime")
sys.modules["jet_runtime"] = jet
exec(compile(source, str(path), "exec"), jet.__dict__)


def boom(_args):
    raise RuntimeError("boom")


FUNCTIONS = {
    "limit": ("double, double, double -> double", lambda a: a[1] if a[0] < a[1] else a[2] if a[0] > a[2] else a[0]),
    "count_keys": ("json -> int", lambda a: len(a[0]) if isinstance(a[0], (dict, list)) else 0),
    "echo": ("json -> json", lambda a: a[0]),
    "bad_result": ("int -> int", lambda a: "oops"),
    "boom": ("int -> int", boom),
}


inexact = False
c_pow = math.pow


def noting_pow(a, b):
    """math.pow, noting when the result is rounded: see "inexact" in compare.py."""
    global inexact
    r = c_pow(a, b)
    inexact |= math.isfinite(r) and not (r.is_integer() and abs(r) < 2**53)
    return r


math.pow = noting_pow


def js_numbers(text):
    """The inputs as JSON.parse reads them, with ints past 2^53 as doubles; the text itself if it isn't JSON."""
    def constant(name):
        raise ValueError(f"{name} is not JSON")

    try:
        value = json.loads(text, parse_int=lambda t: int(t) if abs(int(t)) < 2**53 else float(t), parse_constant=constant)
    except ValueError:
        return text
    return text if isinstance(value, str) else value  # a string would be read as JSON text


def least_limit(program, inputs):
    """The smallest limit that the evaluation doesn't reach, which is the work it does, or None if it reaches any."""
    enough = lambda limit: "more work than its limit" not in run(program, inputs, limit).get("error", "")
    high = 1
    while not enough(high):
        high *= 8
        if high > 10**7:
            return None
    low = -1  # not enough
    while high - low > 1:
        middle = (low + high) // 2
        if middle >= 0 and enough(middle):
            high = middle
        else:
            low = middle
    return high


def run(program, inputs, max_work):
    if JS_INTS:
        inputs = js_numbers(inputs)
    try:
        problems = jet.validate(program, FUNCTIONS)
        if problems:
            return {"problems": problems}
        return {"outputs": jet.Program(program, FUNCTIONS, max_work=max_work).evaluate(inputs)}
    except jet.JetRuntimeError as e:
        return {"error": str(e)}
    except Exception as e:
        return {"crash": f"{type(e).__name__}: {e}"}


for line in sys.stdin.buffer:
    program, inputs, max_work = line.decode()[:-1].split("\t")
    inexact = False
    answer = {"work": least_limit(program, inputs)} if max_work == "?" else run(program, inputs, int(max_work))
    print(json.dumps(answer | {"inexact": inexact}), flush=True)
