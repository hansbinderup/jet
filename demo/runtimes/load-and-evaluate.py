import json
import sys
from pathlib import Path

from jet_runtime import JetError, JetRuntimeError, Program

# Load once: parses and type-checks the rule. Takes JSON text or a dict.
# A broken rule raises JetError here.
try:
    rules = Program(Path("shipping.jet.json").read_text())
except JetError as e:
    sys.exit(f"rule rejected: {e}")


# Evaluate as often as you like. Bad inputs raise JetRuntimeError.
def shipping(inputs: dict) -> dict | None:
    try:
        return rules.evaluate(inputs)
    except JetRuntimeError as e:
        print(f"evaluation failed: {e}", file=sys.stderr)
        return None


basket = [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]
print(json.dumps(shipping({"orders": basket, "country": "SE"})))                       # {"fee": 39, "total": 271.0}
print(json.dumps(shipping({"orders": basket, "country": "US", "is_member": True})))   # {"fee": 0, "total": 271.0}
