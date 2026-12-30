"""A tiny app that uses the built wheel, run by CI to check the package installs and imports.

See `npm run test:packages` in package.json.
"""
from jet_lang_runtime import VERSION, JetError, Program, validate

rules = Program({
    "jet": VERSION,
    "inputs": {"total": "double", "is_member": "bool = false"},
    "steps": {"fee": "if is_member || total >= 500 then 0 else 39"},
    "outputs": ["fee"],
})
out = rules.evaluate({"total": 120})
assert out == {"fee": 39}, out

problems = validate({"jet": VERSION, "steps": {"a": "b + 1"}, "outputs": ["a"]})
assert problems and problems[0]["code"] == "unknown_name", problems

try:
    Program("{")
    raise AssertionError("expected a JetError")
except JetError:
    pass

print("jet-lang-runtime package OK", out)
