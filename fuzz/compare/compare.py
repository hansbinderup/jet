#!/usr/bin/env python3
"""Runs the same random rules in every runtime and reports where they disagree, or are all wrong.

    python3 generator/generate.py && python3 fuzz/compare/compare.py --seconds 60
    python3 fuzz/compare/compare.py --runtimes js,rust --seed 7
    python3 fuzz/compare/compare.py --replay build/fuzz/crashes/compare-1a2b3c4d

First it runs the seeds of the other fuzzers (fuzz/make-seeds.py), then rules made by rules.py, valid and
broken, and by laws.py, which knows what the answer must be: that finds a bug that every runtime has.
When runtimes disagree or an answer breaks a law, the rule is made as small as it can be while that is so,
printed with what each runtime said, and saved in the format the other fuzzers use (fuzz/README.md).

Some rules get a limit on their work that is just enough, or just not (SPEC.md, "Work"), so every runtime
has to count the same. It is in the rule, as "description": "max_work=37".

Each runtime has a small program in runners/ that keeps running. It reads one case per line, the rule
and the inputs as JSON and the limit with tabs between them, and answers each with one line of JSON:

    {"problems": [...]}    the rule doesn't load: what validate() reports
    {"error": "..."}       evaluating failed with the runtime's own error
    {"outputs": {...}}     the result; NaN and infinity are null, as in JSON text
    {"unsupported": why}   micro-jet only: outside its subset, so there is nothing to compare
    {"crash": "..."}       anything else, always a bug

The Python and JavaScript answers also have "inexact", which is true when a power was rounded. SPEC.md
doesn't say how exact pow is, and JavaScript, Dart and the JVM have their own instead of the C library's, so
the last digit can differ. That can change anything after it, so those aren't compared then.
"""
import argparse
import hashlib
import itertools
import json
import math
import os
import random
import re
import selectors
import shutil
import subprocess
import sys
import threading
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import laws
import rules
from rules import text_of

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
RUNNERS = HERE / "runners"
BUILD = ROOT / "build" / "fuzz-compare"

HANG = 10  # seconds without an answer
BATCH = 200


# ---------------------------------------------------------------- the runtimes

def build_cmake(target):
    env = {"CXX": shutil.which("clang++") or "c++"} | os.environ
    subprocess.run(["cmake", "-S", RUNNERS, "-B", BUILD / target], check=True, stdout=subprocess.DEVNULL, env=env)
    subprocess.run(["cmake", "--build", BUILD / target, "--target", f"compare-{target}"], check=True, stdout=subprocess.DEVNULL)
    return [BUILD / target / f"compare-{target}"]


def build_rust():
    subprocess.run(["cargo", "build", "--quiet", "--release", "--manifest-path", RUNNERS / "Cargo.toml", "--target-dir", BUILD / "rust"], check=True)
    return [BUILD / "rust" / "release" / "compare-rust"]


def build_csharp():
    subprocess.run(["dotnet", "build", "--nologo", "-v", "quiet", "-c", "Release", "-o", BUILD / "csharp", RUNNERS], check=True)
    return [BUILD / "csharp" / "Compare"]


def build_kotlin():
    subprocess.run(["gradle", "-p", RUNNERS, "--quiet", "installDist"], check=True)
    return ["java", "-cp", f"{BUILD}/kotlin/install/compare-kotlin/lib/*", "CompareKt"]


def build_swift():
    out = BUILD / "swift"
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run(["swiftc", "-O", "-parse-as-library", "-module-name", "Compare", ROOT / "dist/swift/Jet.swift", RUNNERS / "swift.swift",
                    "-o", out / "compare-swift"], check=True)
    return [out / "compare-swift"]


def build_dart():
    out = BUILD / "dart"
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run(["dart", "compile", "exe", "--verbosity=error", "-o", out / "compare-dart", RUNNERS / "dart.dart"],
                   check=True, stdout=subprocess.DEVNULL)
    return [out / "compare-dart"]


PYTHON = [sys.executable, RUNNERS / "python.py"]
RUNTIMES = {
    "python": lambda: PYTHON,
    "cpp": lambda: build_cmake("cpp"),
    "rust": build_rust,
    "csharp": build_csharp,
    "kotlin": build_kotlin,
    "swift": build_swift,
    "dart": build_dart,
    "js": lambda: ["node", RUNNERS / "js.mjs"],
    "c-micro": lambda: build_cmake("c-micro"),
}
# JavaScript's ints are exact up to 2^53 and an overflow after that, which SPEC.md allows. So it is
# compared with the Python runtime with its limits set there, not with the others.
JS_REFERENCE = "python with JavaScript's ints"
OWN_POW = {"js", "dart", "kotlin"}


class Runner:
    """One runtime's program, started again if it crashes or hangs."""

    def __init__(self, name, command):
        self.name, self.command = name, [str(c) for c in command]
        self.process = None

    def start(self):
        self.process = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.buffer = b""

    def stop(self):
        if self.process:
            self.process.kill()
            self.process.wait()
            self.process.stdin.close()
            self.process.stdout.close()
            self.process = None

    def run(self, lines):
        """The answer to each line."""
        answers = []
        while len(answers) < len(lines):
            if not self.process:
                self.start()
            answers += self.read(lines[len(answers):])
            if len(answers) < len(lines):  # stopped at the next line
                code = self.process.poll()
                why = "hangs" if code is None else f"exited with {code}"
                self.stop()
                answers.append({"crash": why})
        return answers

    def read(self, lines):
        def write(pipe):
            try:
                pipe.write("".join(lines).encode())
                pipe.flush()
            except (BrokenPipeError, ValueError):
                pass  # it crashed, or was stopped

        # From a thread: the program stops reading while its answers aren't read.
        writer = threading.Thread(target=write, args=(self.process.stdin,), daemon=True)
        writer.start()
        answers = []
        with selectors.DefaultSelector() as selector:
            selector.register(self.process.stdout, selectors.EVENT_READ)
            while len(answers) < len(lines):
                if not selector.select(HANG):
                    return answers
                data = os.read(self.process.stdout.fileno(), 1 << 20)
                if not data:
                    self.process.wait()
                    return answers
                *done, self.buffer = (self.buffer + data).split(b"\n")
                answers += [parse_answer(line) for line in done]
        writer.join()
        return answers


def parse_answer(line):
    def unique(pairs):
        if len({k for k, _ in pairs}) < len(pairs):
            raise ValueError("a key twice")
        return dict(pairs)

    try:
        return json.loads(line.decode(), object_pairs_hook=unique)
    except ValueError as e:
        return {"crash": f"answered with invalid JSON ({e}): {line[:300]!r}"}


# ---------------------------------------------------------------- comparing

INT64 = range(-(2**63), 2**63)


def same(a, b):
    """Equal, with numbers compared by value. JSON text doesn't say which numbers are doubles, and a
    double past int64 may be written with or without an exponent, so there the nearest double counts."""
    if isinstance(a, float) and not math.isfinite(a):
        a = None
    if isinstance(b, float) and not math.isfinite(b):
        b = None
    if type(a) in (int, float) and type(b) in (int, float):
        if type(a) is type(b) is int and a in INT64 and b in INT64:
            return a == b
        return as_double(a) == as_double(b)
    if type(a) is not type(b):
        return False
    if isinstance(a, list):
        return len(a) == len(b) and all(map(same, a, b))
    if isinstance(a, dict):
        return a.keys() == b.keys() and all(same(v, b[k]) for k, v in a.items())
    return a == b


def as_double(v):
    try:
        return float(v)
    except OverflowError:
        return math.inf


def comparable(answer):
    """A copy of the answer without the parts that come from a platform's own JSON parser."""
    if "problems" in answer:
        return answer | {"problems": [p | {"message": "not valid JSON"} if p["code"] == "invalid_json" else p for p in answer["problems"]]}
    if answer.get("error", "").startswith("inputs: not valid JSON"):
        return answer | {"error": "inputs: not valid JSON"}
    if "error" in answer:  # C++ has it from what(), a C string, which ends at a NUL character
        return answer | {"error": answer["error"].split("\0")[0]}
    return dict(answer)


def round_ints(v):
    """What is left of ints past 2^53 in JavaScript, where json data keeps them as doubles."""
    if type(v) is int:
        return as_double(v)
    if isinstance(v, list):
        return [round_ints(x) for x in v]
    if isinstance(v, dict):
        return {k: round_ints(x) for k, x in v.items()}
    return v


def micro_agrees(micro, other, repeated=()):
    """micro-jet has its own, shorter messages, and stops at the first problem it finds. That can be
    another one in the same expression: it checks the parts as it reads them. For the same reason it
    may refuse an input that is there again, which the others don't look at."""
    if "unsupported" in micro:
        return True
    if "problems" in micro:
        # A step that uses one with a problem isn't looked at, but micro-jet sees a call without arguments
        # before it knows that.
        if micro["problems"][0]["code"] == "invalid_call" and any(p["path"].startswith("steps.") for p in other.get("problems", [])):
            return True
        # In C a name ends at a NUL character.
        return micro["problems"][0]["path"] in [p["path"].split("\0")[0] for p in other.get("problems", [])]
    if "error" in micro:
        return "error" in other or micro["error"].startswith(tuple(f"{key}: expected" for key in repeated))
    return same(micro, other)


# JSON text can hold half a surrogate pair, which is no character. RFC 8259 leaves open what a parser does
# with it: some refuse the text, and others pass it on.
LONE_SURROGATE = re.compile(r"\\\\|\\u[dD][89abAB]\w\w\\u[dD][c-fC-F]\w\w|(\\u[dD][89a-fA-F]\w\w)")


# Two limits that are a parser's own, as RFC 8259 allows. The C++ and Rust readers refuse a number too large
# for a double, which the others read as infinity; and text nested past 512 levels is refused by some.
NUMBER = re.compile(r"-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?")


def up_to_the_parser(case):
    return any(
        any(m[1] for m in LONE_SURROGATE.finditer(part))
        or any(math.isinf(float(n)) for n in NUMBER.findall(part) if len(n) > 300 or "e" in n.lower())
        or part.count("[") + part.count("{") > 500
        for part in case
    )


def repeated_inputs(case):
    """The inputs that are there more than once."""
    found = []

    def note(pairs):
        nonlocal found
        found = pairs  # the last object to end is the outermost
        return None

    try:
        json.loads(case[1], object_pairs_hook=note)
    except ValueError:
        return set()
    return {key for key, n in Counter(key for key, _ in found).items() if n > 1}


def disagreement(answers, repeated=()):
    """The runtimes in groups that agree, the largest first, or None if there is one group."""
    answers = {name: comparable(a) for name, a in answers.items()}
    inexact = any([a.pop("inexact", False) for a in answers.values()])
    # Where the size of ints makes no difference, JavaScript is compared with all of them.
    small = "js" in answers and same(round_ints(answers[JS_REFERENCE]), round_ints(answers["python"]))
    apart = {"c-micro", JS_REFERENCE} | (set() if small else {"js"})
    groups = []
    for name, a in answers.items():
        if name in apart or inexact and name in OWN_POW:
            continue
        for group in groups:
            if same(a, answers[group[0]]) or name == "js" and same(round_ints(a), round_ints(answers[group[0]])):
                group.append(name)
                break
        else:
            groups.append([name])
    groups.sort(key=len, reverse=True)
    if "js" in answers and not small and not inexact:
        if not same(round_ints(answers["js"]), round_ints(answers[JS_REFERENCE])):
            groups.append(["js"])
    if groups and "c-micro" in answers and not micro_agrees(answers["c-micro"], answers[groups[0][0]], repeated):
        groups.append(["c-micro"])
    crashed = any("crash" in a for a in answers.values())
    return groups if crashed or len(groups) > 1 else None


def kind(answer):
    """What sort of answer it is, without the values, to tell one bug from another."""
    for key in ("crash", "error"):
        if key in answer:
            return key + " " + re.sub(r"'.*'|\".*\"|[-+]?[\d.]+(e[-+]?\d+)?|\b\w+\(\)", "_", answer[key].split("\n")[0], flags=re.S)[:80]
    if "problems" in answer:
        return "problems " + " ".join(p["code"] for p in answer["problems"])
    return next(iter(answer))


def signature(answers, groups):
    return " | ".join(f"{','.join(g)}: {kind(answers[g[0]])}" for g in groups)


def judge(case, answers):
    """(signature, groups, headline) of what is wrong with the answers to a case, or None."""
    groups = disagreement(answers, repeated_inputs(case))
    if groups and (any("crash" in a for a in answers.values()) or not up_to_the_parser(case)):
        return signature(answers, groups), groups, "The runtimes disagree"
    if groups or not ('"law_' in case[0] or '"twin_' in case[0]):
        return None
    if LIMIT.search(case[0]) and "more work than its limit" in answers["python"].get("error", ""):
        return None
    # They agree, so one answer is enough: JavaScript's differs only where its ints end.
    try:
        program, inputs = map(json.loads, case)
    except ValueError:
        return None
    verdict = laws.broken(program, inputs, answers["python"], same)
    if not verdict:
        return None
    law, why = verdict
    return f"{law}: {kind(answers['python'])}", None, f"Every runtime breaks {law}: {why}"


# ---------------------------------------------------------------- cases

MAX_WORK = json.loads((ROOT / "spec" / "jet.spec.json").read_text(encoding="utf-8"))["limits"]["max_work"]
LIMIT = re.compile(r'"max_work=(\d+)"')


def line_of(case, limit=None):
    """A case as a runner reads it. JSON strings hold no raw line breaks or tabs, so any there are are
    whitespace between tokens (or a syntax error, whose text isn't compared)."""
    given = LIMIT.search(case[0])
    return "\t".join([re.sub(r"[\t\r\n]", " ", part) for part in case] + [limit or (given[1] if given else str(MAX_WORK))]) + "\n"


def read_case(path):
    program, _, inputs = path.read_bytes().decode(errors="replace").partition("\0")
    return program, inputs or "{}"


# In turn: the same rules in every runtime, broken ones, and ones with a known answer.
MAKERS = [rules.make, rules.make_broken, laws.make]


class Messages:
    """Which of the messages in spec/messages.json have come up, to see what the random rules don't reach."""

    # The host functions here are the same for every rule, and are registered well. The parser only takes a
    # lambda where the checker allows one, so unexpected_lambda is a second line of defence.
    ELSEWHERE = {"function_name", "function_builtin", "function_signature", "function_parameters", "unexpected_lambda"}

    def __init__(self):
        spec = json.loads((ROOT / "spec" / "messages.json").read_text(encoding="utf-8"))
        groups = [*(g for g in spec["load"].values() if isinstance(g, dict)), spec["runtime"]]
        self.templates = {}
        for name, template in ((n, t) for g in groups for n, t in g.items() if n != "$comment" and n not in self.ELSEWHERE):
            parts = re.split(r"\{\w+(?::int)?\}", template.replace("{{", "\1").replace("}}", "\2"))
            self.templates[name] = re.compile(".*".join(re.escape(p.replace("\1", "{").replace("\2", "}")) for p in parts) + r"\Z", re.S)
        self.missed = set(self.templates)

    def note(self, answer):
        for text in [p["message"] for p in answer.get("problems", [])] + ([answer["error"]] if "error" in answer else []):
            self.missed -= {name for name in self.missed if self.templates[name].search(text)}


class Fuzzer:
    def __init__(self, names):
        with ThreadPoolExecutor() as pool:
            commands = dict(zip(names, pool.map(lambda n: RUNTIMES[n](), names)))
        if "js" in names:
            commands[JS_REFERENCE] = [*PYTHON, "--js-ints"]
        self.runners = [Runner(name, command) for name, command in commands.items()]
        self.pool = ThreadPoolExecutor(len(self.runners))

    def run(self, cases):
        """For each case, {runtime: answer}."""
        lines = [line_of(c) for c in cases]
        every = self.pool.map(lambda r: r.run(lines), self.runners)
        return [dict(zip([r.name for r in self.runners], one)) for one in zip(*every)]

    def limited(self, cases, r):
        """The cases, half of them with a limit that is all the work they do, or one less."""
        out = []
        for case, answer in zip(cases, self.runners[0].run([line_of(c, "?") for c in cases])):
            work = answer.get("work")
            if work and r.random() < 0.5:
                program, inputs = json.loads(case[0]), case[1]
                case = json.dumps(program | {"description": f"max_work={work - r.randint(0, 1)}"}, ensure_ascii=False), inputs
            out.append(case)
        return out

    def finding(self, case):
        """The signature of what is wrong with the answers, or None."""
        found = judge(case, self.run([case])[0])
        return found and found[0]

    def shrink(self, case, seconds=20):
        """The smallest case found in a while with the same thing wrong."""
        want = self.finding(case)
        try:
            program, inputs = map(json.loads, case)
        except ValueError:
            return self.shrink_text(case, want, seconds)
        if text_of(program, inputs) != case and self.finding(text_of(program, inputs)) != want:
            return case
        until = time.monotonic() + seconds
        progress = want is not None
        while progress and time.monotonic() < until:
            progress = False
            candidates = simpler(program, inputs)
            while time.monotonic() < until and (some := list(itertools.islice(candidates, 32))):  # many at a time is much faster
                texts = [text_of(*c) for c in some]
                good = [c for c, text, answers in zip(some, texts, self.run(texts)) if (judge(text, answers) or [None])[0] == want]
                if good:
                    program, inputs = good[0]
                    progress = True
                    break
        return text_of(program, inputs)

    def shrink_text(self, case, want, seconds):
        """The same for text that isn't JSON: leaves parts out."""
        until = time.monotonic() + seconds
        for which in 0, 1:
            size = len(case[which]) // 2
            while size:
                i = 0
                while i < len(case[which]) and time.monotonic() < until:
                    smaller = list(case)
                    smaller[which] = case[which][:i] + case[which][i + size :]
                    if self.finding(smaller) == want:
                        case = tuple(smaller)
                    else:
                        i += size
                size //= 2
        return case

    def close(self):
        for r in self.runners:
            r.stop()


def simpler(program, inputs):
    """Smaller versions of a case, the biggest steps first."""
    if isinstance(program, dict):
        for section in ("steps", "inputs", "types"):
            members = program.get(section)
            if not isinstance(members, dict):
                continue
            for name in members:
                left = {k: v for k, v in members.items() if k != name}
                outputs = program.get("outputs")
                if isinstance(outputs, list):
                    outputs = [o for o in outputs if o != name] or list(left)[:1]
                yield program | {section: left, "outputs": outputs}, {k: v for k, v in inputs.items() if k != name} if isinstance(inputs, dict) else inputs
        if isinstance(program.get("outputs"), list) and len(program["outputs"]) > 1:
            for i in range(len(program["outputs"])):
                yield program | {"outputs": program["outputs"][:i] + program["outputs"][i + 1 :]}, inputs
        if isinstance(program.get("steps"), dict):
            frozen = laws.frozen(program)
            for name, text in program["steps"].items():
                if isinstance(text, str) and name not in frozen:
                    for shorter in simpler_text(text):
                        yield program | {"steps": program["steps"] | {name: shorter}}, inputs
        if isinstance(program.get("types"), dict):
            for name, fields in program["types"].items():
                if isinstance(fields, dict):
                    for f in fields:
                        yield program | {"types": program["types"] | {name: {k: v for k, v in fields.items() if k != f}}}, inputs
    for value in simpler_value(inputs):
        yield program, value


def simpler_text(text):
    ts = rules.tokens(text)
    n = len(ts)
    # A part in brackets instead of the whole, or a constant instead of a part.
    pairs, opened = [], []
    for i, t in enumerate(ts):
        if t in "([" and t:
            opened.append(i)
        elif t in ")]" and opened:
            pairs.append((opened.pop(), i))
    for i, j in sorted(pairs, key=lambda p: p[0] - p[1]):
        yield "".join(ts[i + 1 : j])
        for constant in ("0", "1.5", "'a'", "true", "[1]"):
            if j - i > 1:
                yield "".join(ts[: i + 1] + [constant] + ts[j:])
    size = n // 2
    while size:
        for i in range(0, n - size + 1, max(1, size // 2)):
            yield "".join(ts[:i] + ts[i + size :])
        size //= 2
    for i, t in enumerate(ts):
        if len(t) > 3 and t[0] in "'\"":
            for k in range(1, len(t) - 1):
                yield "".join(ts[:i] + [t[:k] + t[k + 1 :]] + ts[i + 1 :])
        elif t[0].isdigit() and t not in ("0", "1"):
            yield "".join(ts[:i] + ["1"] + ts[i + 1 :])


def simpler_value(v):
    if isinstance(v, dict):
        for k in v:
            yield {x: y for x, y in v.items() if x != k}
        for k, x in v.items():
            for y in simpler_value(x):
                yield v | {k: y}
    elif isinstance(v, list):
        if len(v) > 3:
            yield v[: len(v) // 2]
            yield v[len(v) // 2 :]
        for i in range(len(v)):
            yield v[:i] + v[i + 1 :]
        for i, x in enumerate(v):
            for y in simpler_value(x):
                yield v[:i] + [y] + v[i + 1 :]
    elif isinstance(v, str) and v:
        for i in range(len(v)):
            yield v[:i] + v[i + 1 :]
    elif isinstance(v, (int, float)) and not isinstance(v, bool) and v not in (0, 1):
        yield 0
        yield 1


# ---------------------------------------------------------------- reporting

def show(case, answers, groups):
    out = []
    try:
        program = json.loads(case[0])
        for section in ("types", "inputs", "steps", "outputs"):
            if program.get(section):
                out.append(f"  {section}: {json.dumps(program[section], ensure_ascii=False)}")
        rest = {k: v for k, v in program.items() if k not in ("jet", "types", "inputs", "steps", "outputs")}
        if rest:
            out.append(f"  also: {json.dumps(rest, ensure_ascii=False)}")
    except (ValueError, AttributeError):
        out.append(f"  rule: {case[0]}")
    out.append(f"  with: {case[1]}")
    if not groups:  # every answer, with the runtimes that said exactly the same together
        said = {}
        for name, answer in answers.items():
            said.setdefault(json.dumps(answer | {"inexact": None}), []).append(name)
        groups = list(said.values())
    for group in groups:
        answer = {k: v for k, v in answers[group[0]].items() if k != "inexact"}
        out.append(f"  -> {', '.join(group)}: {json.dumps(answer, ensure_ascii=False)}")
    if ["js"] in groups:
        out.append(f"  -> {JS_REFERENCE}: {json.dumps(answers[JS_REFERENCE], ensure_ascii=False)}")
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=int, default=60)
    ap.add_argument("--seed", type=int, default=None, help="for the same rules again (default: a new one, which is printed)")
    ap.add_argument("--runtimes", default=",".join(RUNTIMES), help="comma-separated, default all, and python always: " + ",".join(RUNTIMES))
    ap.add_argument("--replay", type=Path, nargs="+", help="only run these saved cases, and show every answer")
    ap.add_argument("--seeds", type=Path, default=ROOT / "build" / "fuzz" / "seeds", help="the seeds to run first")
    ap.add_argument("--crashes", type=Path, default=ROOT / "build" / "fuzz" / "crashes", help="where disagreements are saved")
    ap.add_argument("--no-seeds", action="store_true", help="start with the random rules")
    ap.add_argument("--max-bugs", type=int, default=10, help="stop after this many different ones")
    a = ap.parse_args()
    # A runtime may answer with half a surrogate pair, which can't be printed as it is.
    sys.stdout.reconfigure(errors="backslashreplace")
    names = ["python"] + [n for n in a.runtimes.split(",") if n != "python"]
    if unknown := set(names) - set(RUNTIMES):
        ap.error(f"unknown runtimes: {', '.join(unknown)}")
    if len(names) < 2:
        ap.error("comparing needs another runtime than python")

    fuzzer = Fuzzer(names)
    if a.replay:
        failed = False
        for path in a.replay:
            case = read_case(path)
            answers = fuzzer.run([case])[0]
            _, groups, headline = judge(case, answers) or (None, None, None)
            failed |= headline is not None
            print(f"{path}: {headline or 'Every runtime agrees'}\n{show(case, answers, groups)}")
        fuzzer.close()
        return int(failed)

    seed = random.randrange(2**32) if a.seed is None else a.seed
    seeds = [read_case(p) for p in sorted(a.seeds.iterdir())] if a.seeds.is_dir() and not a.no_seeds else []
    print(f"{', '.join(names)}: {len(seeds)} seeds, then random rules with --seed {seed}", flush=True)
    a.crashes.mkdir(parents=True, exist_ok=True)

    started = time.monotonic()
    messages = Messages()
    found, kinds, runs, made = set(), Counter(), 0, 0
    while len(found) < a.max_bugs and (seeds or time.monotonic() - started < a.seconds):
        if seeds:
            cases, seeds = seeds[:BATCH], seeds[BATCH:]
        else:
            cases = [MAKERS[i % len(MAKERS)](random.Random(f"{seed}/{made + i}")) for i in range(BATCH)]
            cases = fuzzer.limited(cases, random.Random(f"{seed}/{made}/limits"))
            made += BATCH
        for case, answers in zip(cases, fuzzer.run(cases)):
            runs += 1
            kinds[next(iter(answers[names[0]]))] += 1
            kinds["micro"] += "c-micro" in answers and "unsupported" not in answers["c-micro"]
            messages.note(answers["python"])
            finding = judge(case, answers)
            if not finding or finding[0] in found:
                continue
            found.add(finding[0])
            smaller = fuzzer.shrink(case)
            answers = fuzzer.run([smaller])[0]
            _, groups, headline = judge(smaller, answers) or finding
            data = "\0".join(smaller).encode()
            path = a.crashes / f"compare-{hashlib.sha1(data).hexdigest()[:8]}"
            path.write_bytes(data)
            print(f"\n{headline}, saved as {path}:\n{show(smaller, answers, groups)}", flush=True)
            if len(found) >= a.max_bugs:
                break
    seconds = time.monotonic() - started
    fuzzer.close()
    share = {k: f"{100 * v / runs:.0f}%" for k, v in kinds.items()}
    print(f"\n{len(found)} findings. Of the rules, {share.get('outputs', '0%')} gave outputs, {share.get('error', '0%')} a runtime "
          f"error and {share.get('problems', '0%')} didn't load; micro-jet could run {share.get('micro', '0%')}.")
    if messages.missed:
        print(f"Of the {len(messages.templates)} error messages, these didn't come up: {', '.join(sorted(messages.missed))}.")
    # As libFuzzer says it, for scripts/fuzz-totals.py.
    print(f"Done {runs} runs in {seconds:.0f} second(s)")
    return int(bool(found))


if __name__ == "__main__":
    sys.exit(main())
