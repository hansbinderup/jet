from pathlib import Path

from jet_lang_runtime import JetError
from jet_lang_runtime.bytecode import Target, to_bytecode

# Compile on the server or in your build; devices load the file with microjet_load_bytecode.
rules = Path("shipping.jet.json").read_text()
data = to_bytecode(rules)                       # bytes
Path("shipping.jetb").write_bytes(data)
print(f"shipping.jetb: {len(data)} bytes")      # shipping.jetb: 370 bytes

# Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
try:
    to_bytecode(rules, target=Target.NUMERIC)
except JetError as e:
    print(f"{e.code}: {e.message}")             # unsupported: the target has no strings ...
