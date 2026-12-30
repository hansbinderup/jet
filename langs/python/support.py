# Shared helpers for the Python runtime. Spliced into jet_lang_runtime.py by the generator.


class JetRuntimeError(Exception):
    """Evaluation failed (invalid input, division by zero, index out of range, ...)."""


class JetMissing(JetRuntimeError):
    """Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it."""


def fail(msg):
    raise JetRuntimeError(msg)


def fail_missing(msg):
    raise JetMissing(msg)


def to_double(v):
    """A number as a float. JSON text can hold an int that is too large, which is infinity in the other runtimes."""
    try:
        return float(v)
    except OverflowError:
        return float("inf") if v > 0 else float("-inf")
