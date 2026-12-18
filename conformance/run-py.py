#!/usr/bin/env python3
"""Runs the conformance suite against the generated Python runtime.

    python3 conformance/run-py.py [path/to/jet_runtime.py] [filter]
"""
import copy
import importlib.util
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
runtime = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "dist" / "python" / "jet_runtime.py"
name_filter = sys.argv[2] if len(sys.argv) > 2 else None

spec = importlib.util.spec_from_file_location("jet_runtime", runtime)
jet = importlib.util.module_from_spec(spec)
spec.loader.exec_module(jet)

FETCH_URL = "https://api.example/items"
FETCH_RESPONSE = {
    "data": {
        "items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}],
        "count": 2,
        "next": None,
    },
}


def boom(args):
    raise ValueError("boom")


# Test host functions; see conformance/README.md.
TEST_FUNCTIONS = {
    "matches": {"sig": "string, string -> bool", "fn": lambda a: re.search(a[1], a[0]) is not None},
    "limit": {"sig": "double, double, double -> double", "fn": lambda a: min(max(a[0], a[1]), a[2])},
    "total_qty": {"sig": "list<Item> -> int", "fn": lambda a: sum(i["qty"] for i in a[0])},
    "point": {"sig": "int, int -> Point", "fn": lambda a: {"x": a[0], "y": a[1]}},
    "bad_result": {"sig": "int -> int", "fn": lambda a: "oops"},
    "boom": {"sig": "int -> int", "fn": boom},
    "fetch": {"sig": "string -> json",
              "fn": lambda a: copy.deepcopy(FETCH_RESPONSE) if a[0] == FETCH_URL else {"error": "not found"}},
    "count_keys": {"sig": "json -> int", "fn": lambda a: len(a[0])},
}


def is_number(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def same(a, b):
    """Deep equality where numbers compare by value (3 == 3.0)."""
    if isinstance(a, list) or isinstance(b, list):
        return isinstance(a, list) and isinstance(b, list) and len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    if isinstance(a, dict) or isinstance(b, dict):
        return isinstance(a, dict) and isinstance(b, dict) and a.keys() == b.keys() and all(same(a[k], b[k]) for k in a)
    if is_number(a) and is_number(b):
        return a == b
    return type(a) is type(b) and a == b


def check_problems(suite, problems):
    """Compares validate() output with the suite's expectation; returns a reason, or None if it matches."""
    show = json.dumps(problems)
    if "problems" in suite:
        if len(problems) != len(suite["problems"]):
            return f"expected {len(suite['problems'])} problems, got {show}"
        for i, want in enumerate(suite["problems"]):
            got = problems[i]
            for key in ("code", "path", "line", "column", "hint"):
                if got.get(key) != want.get(key):
                    return f"problem {i}: expected {key} {json.dumps(want.get(key))}, got {show}"
            if "message" in want and want["message"] not in got["message"]:
                return f"problem {i}: expected message containing '{want['message']}', got {show}"
        return None
    if "compile_error" in suite:
        want = suite["compile_error"]
        hit = any(want in f"{p['path']}: {p['message']}" or want in p["message"] for p in problems)
        return None if hit else f"expected a problem containing '{want}', got {show}"
    return f"expected no problems, got {show}" if problems else None


def show(v):
    return json.dumps(v, allow_nan=True)


passed = 0
failures = []
for path in sorted((ROOT / "conformance" / "cases").glob("*.json")):
    file = path.name
    if name_filter and name_filter not in file:
        continue
    suite = json.loads(path.read_text(encoding="utf-8"))
    functions = {f: TEST_FUNCTIONS[f] for f in suite.get("functions", [])}
    source = suite["source"] if "source" in suite else suite["program"]  # "source": raw text, for invalid JSON

    # validate() must agree with loading: no problems for a good program, the listed ones otherwise.
    vproblem = check_problems(suite, jet.validate(source, functions))
    if vproblem:
        failures.append(f"{file}: validate: {vproblem}")
        continue
    if "problems" in suite:
        passed += 1
        continue

    try:
        program = jet.Program(source, functions)
    except jet.JetError as e:
        if "compile_error" in suite and suite["compile_error"] in e.message:
            passed += 1
        else:
            failures.append(f"{file}: load: JetError: {e}")
        continue
    if "compile_error" in suite:
        failures.append(f"{file}: expected load error containing '{suite['compile_error']}'")
        continue
    for c in suite["cases"]:
        where = f"{file} [{c['name']}]"
        try:
            out = program.evaluate(copy.deepcopy(c["inputs"]))
        except jet.JetRuntimeError as e:
            if c.get("error"):
                passed += 1
            else:
                failures.append(f"{where}: raised JetRuntimeError: {e}")
            continue
        except Exception as e:  # noqa: BLE001 - a Python error is a runtime bug
            failures.append(f"{where}: raised {type(e).__name__}: {e}")
            continue
        if c.get("error"):
            failures.append(f"{where}: expected an error, got {show(out)}")
        elif not same(out, c["outputs"]):
            failures.append(f"{where}: expected {show(c['outputs'])}, got {show(out)}")
        else:
            passed += 1

for f in failures:
    print(f"FAIL {f}")
print(f"python: {passed} passed, {len(failures)} failed")
sys.exit(1 if failures else 0)
