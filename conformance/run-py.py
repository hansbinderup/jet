#!/usr/bin/env python3
"""Runs the conformance suite against the generated Python runtime.

    python3 conformance/run-py.py [path/to/jet_runtime.py] [filter] [--write-bytecode DIR] [--target PRESET]

--write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
--target full|numeric|minimal compiles for that micro-jet preset.
--threads N [--seconds S] runs the cases from N threads at once: see "Threads" in conformance/README.md.
"""
import copy
import importlib.util
import json
import re
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
args = sys.argv[1:]


def flag(name):
    if name not in args:
        return None
    i = args.index(name)
    value = args[i + 1]
    del args[i:i + 2]
    return value


write_dir = flag("--write-bytecode")
target_name = flag("--target") or "full"
threads, seconds = int(flag("--threads") or 0), float(flag("--seconds") or 10)
runtime = Path(args[0]) if len(args) > 0 else ROOT / "dist" / "python" / "jet_runtime.py"
name_filter = args[1] if len(args) > 1 else None

spec = importlib.util.spec_from_file_location("jet_runtime", runtime)
jet = importlib.util.module_from_spec(spec)
sys.modules["jet_runtime"] = jet
spec.loader.exec_module(jet)
if write_dir or threads:
    spec = importlib.util.spec_from_file_location("jet_bytecode", runtime.parent / "jet_bytecode.py")
    jet_bytecode = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(jet_bytecode)
    if target_name not in ("full", "numeric", "minimal"):
        sys.exit(f"--target: expected full, numeric or minimal, got {target_name}")
    if write_dir:
        Path(write_dir).mkdir(parents=True, exist_ok=True)
compiled, not_compiled = 0, []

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


def check_error(e, problems):
    """A JetError must carry the same problems as validate(), and be the first of them."""
    want = problems[0]
    for key in ("code", "path", "line", "column", "hint"):
        if getattr(e, key) != want.get(key):
            return f"expected the first problem, {json.dumps(want)}, got JetError with {key} {getattr(e, key)!r}: {e}"
    if not e.message.endswith(want["message"]):
        return f"expected the first problem, '{want['message']}', got '{e.message}'"
    got = [(p.path, p.code) for p in e.problems]
    wanted = [(p["path"], p["code"]) for p in problems]
    return None if got == wanted else f"expected the problems {wanted}, got {got}"


def check_names(program, rules):
    """The names a program gives must be the ones it declares, in order."""
    got = (program.input_names, program.output_names)
    want = (list(rules.get("inputs", {})), rules["outputs"])
    return None if got == want else f"expected the names {want}, got {got}"


def check_work(case, inputs, load):
    """"work" in a case: evaluating passes with that as its limit, and not with one less."""
    work = case.get("work")
    if work is None:
        return None
    try:
        load(work).evaluate(inputs)
    except jet.JetRuntimeError as e:
        return f"with {work} as its limit: {e}"
    if work == 0:
        return None
    try:
        load(work - 1).evaluate(inputs)
    except jet.JetRuntimeError as e:
        return None if f"more work than its limit of {work - 1}" in str(e) else f"with {work - 1} as its limit: {e}"
    return f"passes with {work - 1} as its limit too"


def show(v):
    return json.dumps(v, allow_nan=True)


def suite_functions(suite):
    """Every host function a suite's program calls."""
    functions = {f: TEST_FUNCTIONS[f] for f in suite.get("functions", [])}
    for name, f in suite.get("fixed_functions", {}).items():
        functions[name] = {"sig": f["sig"], "fn": lambda a, returns=f["returns"]: copy.deepcopy(returns)}
    return functions


def suite_runs(suite):
    """Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text."""
    runs = []
    for c in suite.get("cases", []):
        if "inputs_text" in c:
            runs.append((c, "text", c["inputs_text"]))
        else:
            runs += [(c, "values", copy.deepcopy(c["inputs"])), (c, "text", json.dumps(c["inputs"]))]
    return runs


def check_case(program, c, inputs):
    """Runs one case; returns what is wrong, or None if it gave the expected result."""
    try:
        out = program.evaluate(inputs)
    except jet.JetRuntimeError as e:
        return None if c.get("error") else f"raised JetRuntimeError: {e}"
    except Exception as e:  # noqa: BLE001 - a Python error is a runtime bug
        return f"raised {type(e).__name__}: {e}"
    if c.get("error"):
        return f"expected an error, got {show(out)}"
    return None if same(out, c["outputs"]) else f"expected {show(c['outputs'])}, got {show(out)}"


def run_threads(paths):
    """--threads: every thread loads every program and runs every case, on programs that all threads share.

    A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
    """
    suites = []
    for path in paths:
        suite = json.loads(path.read_text(encoding="utf-8"))
        source = suite["source"] if "source" in suite else json.dumps(suite["program"])
        suites.append((path.name, suite, suite_functions(suite), source, suite_runs(suite)))
    programs, failures = {}, []
    loads, evaluations = [0] * threads, [0] * threads
    start, stop = threading.Barrier(threads), threading.Event()

    def check(file, why):
        if why:
            failures.append(f"{file}: {why}")
            if len(failures) >= 20:
                stop.set()

    def load(i, file, suite, functions, source, runs):
        problems = jet.validate(source, functions)
        check(file, check_problems(suite, problems))
        try:
            programs[file] = jet.Program(source, functions)
        except jet.JetError as e:
            check(file, check_error(e, problems) if problems else f"JetError: {e}")
        try:
            jet_bytecode.to_bytecode(source, functions)
        except jet.JetError as e:
            if not problems and e.code != "unsupported":
                check(file, f"to_bytecode: {e}")
        loads[i] += 1

    def evaluate(i, file, suite, functions, source, runs):
        program = programs.get(file)
        if program:
            for c, how, inputs in runs:
                check(file, check_case(program, c, inputs))
            evaluations[i] += len(runs)

    def work(i):
        try:
            start.wait()
            # Together and in the same order, so that the first use of everything happens on many threads.
            for s in suites:
                if stop.is_set():
                    return
                load(i, *s)
                evaluate(i, *s)
            end = time.monotonic() + seconds
            n = i
            while not stop.is_set() and time.monotonic() < end:
                s = suites[n % len(suites)]
                if n % 50 == 0:
                    load(i, *s)
                evaluate(i, *s)
                n += 1
        except Exception as e:  # noqa: BLE001 - a Python error is a runtime bug
            check("a thread", f"raised {type(e).__name__}: {e}")

    sys.setswitchinterval(1e-5)  # with a GIL: switch threads as often as possible
    pool = [threading.Thread(target=work, args=(i,)) for i in range(threads)]
    for t in pool:
        t.start()
    for t in pool:
        t.join()
    for f in failures:
        print(f"FAIL {f}")
    gil = "with" if getattr(sys, "_is_gil_enabled", lambda: True)() else "without"
    print(f"python: {threads} threads {gil} a GIL, {sum(loads)} loads, {sum(evaluations)} evaluations, {len(failures)} failed")
    return not failures


passed = 0
failures = []
paths = [p for p in sorted((ROOT / "conformance" / "cases").glob("*.json")) if not name_filter or name_filter in p.name]
if threads:
    # work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
    sys.exit(0 if run_threads([p for p in paths if not p.name.startswith("work-limit-")]) else 1)
for path in paths:
    file = path.name
    suite = json.loads(path.read_text(encoding="utf-8"))
    functions = suite_functions(suite)
    source = suite["source"] if "source" in suite else suite["program"]  # "source": raw text, for invalid JSON

    for f in suite.get("bad_functions", []):
        want = f"function '{f['name']}': {f['error']}"
        try:
            jet.Program(source, {f["name"]: {"sig": f["sig"], "fn": lambda a: None}})
            failures.append(f"{file}: {want}: loaded")
        except jet.JetError as e:
            if e.code == "invalid_function" and want in str(e):
                passed += 1
            else:
                failures.append(f"{file}: expected invalid_function, {want}, got {e.code}, {e}")

    # validate() must agree with loading: no problems for a good program, the listed ones otherwise.
    problems = jet.validate(source if isinstance(source, str) else json.dumps(source), functions)
    vproblem = check_problems(suite, problems) or check_problems(suite, jet.validate(source, functions))
    if vproblem:
        failures.append(f"{file}: validate: {vproblem}")
        continue

    # Load from text and, unless the case is about the text, from the parsed program.
    try:
        program = jet.Program(source if isinstance(source, str) else json.dumps(source), functions)
        if not isinstance(source, str):
            program = jet.Program(source, functions)
    except jet.JetError as e:
        why = check_error(e, problems) if problems else f"JetError: {e}"
        if why:
            failures.append(f"{file}: load: {why}")
        else:
            passed += 1
        continue
    if problems:
        failures.append(f"{file}: expected a load error, {problems[0]['message']}")
        continue
    names = check_names(program, suite["program"])
    if names:
        failures.append(f"{file}: {names}")
    if jet.VERSION != suite["program"]["jet"]:
        failures.append(f"{file}: VERSION is {jet.VERSION}, the program says {suite['program']['jet']}")
    if write_dir:
        try:
            data = jet_bytecode.to_bytecode(source, functions, getattr(jet_bytecode.Target, target_name.upper()))
            (Path(write_dir) / file.replace(".json", ".jetb")).write_bytes(data)
            compiled += 1
        except jet.JetError as e:
            if e.code == "unsupported":
                not_compiled.append(f"{file}: {e.message}")
            else:
                failures.append(f"{file}: to_bytecode: {e.code}: {e.message}")
    for c, how, inputs in suite_runs(suite):
        why = check_case(program, c, inputs)
        if why:
            failures.append(f"{file} [{c['name']}] ({how}): {why}")
        else:
            why = check_work(c, inputs, lambda limit: jet.Program(source, functions, max_work=limit))
            if why:
                failures.append(f"{where}: {why}")
            else:
                passed += 1

for f in failures:
    print(f"FAIL {f}")
print(f"python: {passed} passed, {len(failures)} failed")
if write_dir:
    print(f"bytecode: {compiled} programs compiled to {write_dir}, {len(not_compiled)} not supported by micro-jet")
sys.exit(1 if failures else 0)
