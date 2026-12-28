# Shared helpers for the Python runtime. Spliced into jet_runtime.py by the generator.


class JetRuntimeError(Exception):
    """Evaluation failed (invalid input, division by zero, index out of range, ...)."""


class JetMissing(JetRuntimeError):
    """Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it."""


def fail(msg):
    raise JetRuntimeError(msg)


def fail_missing(msg):
    raise JetMissing(msg)


# ------------------------------------------------------------------ work
# SPEC.md, "Work". An evaluation's lambda parameters are in a list, lc, that ends with its limit and what is
# left of it.

_WORK_TEXT = @@WORK_TEXT@@  # characters


def _spend(n, lc):
    lc[-1] -= n
    if lc[-1] < 0:
        fail(_Msg.too_much_work(lc[-2]))


# Each counts an operator's argument and returns it.
def _text(s, lc):
    if len(s) >= _WORK_TEXT:
        _spend(len(s) // _WORK_TEXT, lc)
    return s


def _items(xs, lc):
    _spend(len(xs), lc)
    return xs


def _texts(xs, lc):
    _spend(len(xs), lc)
    for s in xs:
        if len(s) >= _WORK_TEXT:
            _spend(len(s) // _WORK_TEXT, lc)
    return xs


def _json_work(v, lc):
    """Counts a json value that leaves the rule. It has its own stack, as json can nest without end."""
    todo = [v]
    while todo:
        j = todo.pop()
        if isinstance(j, str):
            _text(j, lc)
        elif isinstance(j, (list, tuple)):
            todo.extend(_items(j, lc))
        elif isinstance(j, dict):
            _spend(len(j), lc)
            for k in j:
                if isinstance(k, str):  # an app's dict may have others
                    _text(k, lc)
            todo.extend(j.values())


def to_double(v):
    """A number as a float. JSON text can hold an int that is too large, which is infinity in the other runtimes."""
    try:
        return float(v)
    except OverflowError:
        return float("inf") if v > 0 else float("-inf")
