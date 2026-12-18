import json
import re
from pathlib import Path

from jet_runtime import Program

# The app supplies matches(text, regex). Arguments arrive as a list.
functions = {
    "matches": {"sig": "string, string -> bool", "fn": lambda args: re.search(args[1], args[0]) is not None},
}

# Signatures are checked when the rule loads, before anything runs.
rules = Program(Path("signup.jet.json").read_text(), functions=functions)

ok = rules.evaluate({"email": " Ada@Example.com ", "username": "ada_l"})
print(json.dumps(ok))    # {"valid": true, "email_ok": true, "username_ok": true}

bad = rules.evaluate({"email": "ada@example", "username": "Ada L"})
print(json.dumps(bad))   # {"valid": false, "email_ok": false, "username_ok": false}
