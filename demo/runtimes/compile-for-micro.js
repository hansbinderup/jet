import { readFileSync, writeFileSync } from "node:fs";
import { toBytecode, Target } from "@jet-lang/runtime/bytecode";

// Compile on the server or in your build; devices load the file with microjet_load_bytecode.
const rules = readFileSync("shipping.jet.json", "utf8");
const bytes = toBytecode(rules);                 // a Uint8Array
writeFileSync("shipping.jetb", bytes);
console.log(`shipping.jetb: ${bytes.length} bytes`);   // shipping.jetb: 372 bytes

// Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
try {
  toBytecode(rules, { target: Target.numeric });
} catch (e) {
  console.log(`${e.code}: ${e.message}`);   // unsupported: the target has no strings ...
}
