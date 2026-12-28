"""Atheris harness for the Python runtime. Checks the contract every runtime shares
(fuzz/README.md):
  1. validate() never raises, whatever the bytes.
  2. Program() raises only JetError.
  3. validate() reports no problems exactly when Program() succeeds.
  4. evaluate() raises only JetRuntimeError.

    python3 generator/generate.py python && pip install atheris
    python3 fuzz/python/fuzz.py -dict=build/fuzz/jet.dict <corpus dir> build/fuzz/seeds
"""
import json
import sys
from pathlib import Path

import atheris

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "dist" / "python"))
with atheris.instrument_imports():
    import jet_runtime as jet


class FuzzBug(Exception):
    pass


def _boom(_args):
    raise RuntimeError("boom")


# The same host functions in every harness, so programs that call them load everywhere.
FUNCTIONS = {
    "limit": ("double, double, double -> double", lambda a: min(max(a[0], a[1]), a[2])),
    "count_keys": ("json -> int", lambda a: len(a[0])),
    "bad_result": ("int -> int", lambda a: "oops"),
    "boom": ("int -> int", _boom),
}


def test_one(data: bytes) -> None:
    source, nul, rest = data.partition(b"\0")

    try:
        problems = jet.validate(source, FUNCTIONS)
    except Exception as e:
        raise FuzzBug(f"validate raised {type(e).__name__}: {e}") from e

    try:
        # A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
        program = jet.Program(source, FUNCTIONS, max_work=100_000)
    except jet.JetError as e:
        if not problems:
            raise FuzzBug(f"Program() failed but validate found no problems: {e}") from e
        return
    except Exception as e:
        raise FuzzBug(f"Program() raised {type(e).__name__}, not JetError: {e}") from e
    if problems:
        raise FuzzBug(f"validate found problems but Program() succeeded: {problems[0]}")

    try:
        inputs = json.loads(rest) if nul else {}
    except (ValueError, RecursionError):
        return
    try:
        program.evaluate(inputs)
    except jet.JetRuntimeError:
        pass
    except Exception as e:
        raise FuzzBug(f"evaluate raised {type(e).__name__}, not JetRuntimeError: {e}") from e


if __name__ == "__main__":
    atheris.Setup(sys.argv, test_one)
    atheris.Fuzz()
