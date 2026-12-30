import json
from pathlib import Path

from jet_lang_runtime import JetError, JetRuntimeError, Program

# A broken rule fails when it loads, so it can be rejected on upload.
try:
    Program(Path("typo.jet.json").read_text())
except JetError as e:
    print(f"rejected: {e}")   # rejected: steps.fee, column 4: unknown name 'totl'

# A valid rule can still fail on bad input while it runs.
try:
    split = Program(Path("split.jet.json").read_text())
    for inputs in ({"bill": 100, "people": 4}, {"bill": 100, "people": 0}):
        try:
            print(json.dumps(split.evaluate(inputs)))   # {"share": 25}
        except JetRuntimeError as e:
            print(f"failed: {e}")                       # failed: division by zero
except JetError as e:
    print(f"rejected: {e}")
