from pathlib import Path

from jet_lang_runtime import validate

# validate never raises: it returns every problem, so an editor can mark them all.
problems = validate(Path("typo.jet.json").read_text())

for p in problems:
    print(f"{p['path']}:{p['line']}:{p['column']} {p['code']}: {p['message']} ({p['hint']})")
# steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
# steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
