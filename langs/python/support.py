# Shared helpers for the Python runtime. Spliced into jet_runtime.py by the generator.


class JetRuntimeError(Exception):
    """Evaluation failed (invalid input, division by zero, index out of range, ...)."""


class JetMissing(JetRuntimeError):
    """Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it."""


def fail(msg):
    raise JetRuntimeError(msg)


def fail_missing(msg):
    raise JetMissing(msg)
