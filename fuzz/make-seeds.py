#!/usr/bin/env python3
"""Writes the fuzzers' starting corpus and dictionary.

    python3 fuzz/make-seeds.py [out dir, default build/fuzz]

<out>/seeds/ gets one file per program and inputs pair from the conformance cases
and the examples, plus every file in fuzz/regressions/. <out>/jet.dict gets the
language's keywords, operators and method names from spec/jet.spec.json, in
libFuzzer dictionary format, so the fuzzers can splice in real tokens.

Every fuzzer reads the same input format (see fuzz/README.md): the program's
JSON text, then optionally a NUL byte and the inputs as JSON text.
"""
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def seed(program_text: str, inputs=None) -> bytes:
    data = program_text.encode()
    if inputs is not None:
        data += b"\0" + json.dumps(inputs, separators=(",", ":")).encode()
    return data


def seeds():
    for path in sorted((ROOT / "conformance" / "cases").glob("*.json")):
        suite = json.loads(path.read_text())
        text = suite["source"] if "source" in suite else json.dumps(suite["program"])
        cases = suite.get("cases") or [{"inputs": {}}]
        for case in cases:
            if "inputs_text" in case:
                yield seed(text) + b"\0" + case["inputs_text"].encode()
            else:
                yield seed(text, case.get("inputs", {}))
    for path in sorted((ROOT / "demo" / "examples").glob("*.json")):
        example = json.loads(path.read_text())
        yield seed(json.dumps(example["program"]), example.get("inputs", {}))
    for path in sorted((ROOT / "examples").glob("*.jet.json")):
        inputs = path.with_name(path.name.replace(".jet.json", ".inputs.json"))
        yield seed(path.read_text(), json.loads(inputs.read_text()) if inputs.exists() else None)
    for path in sorted((ROOT / "fuzz" / "regressions").iterdir()):
        if path.is_file() and path.name != "README.md":
            yield path.read_bytes()


def dictionary():
    spec = json.loads((ROOT / "spec" / "jet.spec.json").read_text())
    words = set(spec["keywords"]) | set(spec["reserved"])
    words |= {op["token"] for op in spec["binary"] + spec["unary"]}
    words |= {m["name"] for m in spec["methods"]}
    words |= {"=>", "(", ")", "[", "]", ",", ".", "'", "\\\"", "1.5e300", "9223372036854775807"}
    # Program structure and types, as they appear inside the JSON.
    words |= {'"jet"', '"1"', '"types"', '"inputs"', '"steps"', '"outputs"', '"description"',
              "int", "double", "string", "bool", "json", "list<", ">", " = "}
    for w in sorted(words):
        yield '"' + "".join(c if c.isprintable() and c not in '"\\' else "\\x%02x" % ord(c) for c in w) + '"'


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "fuzz"
    seed_dir = out / "seeds"
    seed_dir.mkdir(parents=True, exist_ok=True)
    count = 0
    for data in seeds():
        (seed_dir / hashlib.sha1(data).hexdigest()).write_bytes(data)
        count += 1
    (out / "jet.dict").write_text("\n".join(dictionary()) + "\n")
    print(f"{count} seeds in {seed_dir}, dictionary in {out / 'jet.dict'}")


if __name__ == "__main__":
    main()
