import json
from pathlib import Path

from jet_runtime import JetError, JetRuntimeError, Program

# A broken rule fails when it loads, so it can be rejected on upload.
try:
    Program(Path("typo.jet.json").read_text())
except JetError as e:
    print(f"rejected: {e}")   # rejected: steps.fee, column 4: unknown name 'totl'

# A valid rule can still fail on bad input while it runs.
split = Program(Path("split.jet.json").read_text())
print(json.dumps(split.evaluate({"bill": 100, "people": 4})))   # {"share": 25}
try:
    split.evaluate({"bill": 100, "people": 0})
except JetRuntimeError as e:
    print(f"failed: {e}")     # failed: division by zero
