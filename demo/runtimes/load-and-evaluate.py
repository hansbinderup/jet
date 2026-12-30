import json
from pathlib import Path

from jet_lang_runtime import Program

# Load once: parses and type-checks the rule. Takes JSON text or a dict.
rules = Program(Path("shipping.jet.json").read_text())   # raises JetError: see Handle errors

# Evaluate as often as you like. Each call raises JetRuntimeError on bad inputs.
basket = [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]

sweden = rules.evaluate({"orders": basket, "country": "SE"})
print(json.dumps(sweden))   # {"fee": 39, "total": 271.0}

member = rules.evaluate({"orders": basket, "country": "US", "is_member": True})
print(json.dumps(member))   # {"fee": 0, "total": 271.0}
