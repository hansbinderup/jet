import { readFileSync } from "node:fs";
import { validate } from "@jet-lang/runtime";

// validate never throws: it returns every problem, so an editor can mark them all.
const problems = validate(readFileSync("typo.jet.json", "utf8"));

for (const p of problems) {
  console.log(`${p.path}:${p.line}:${p.column} ${p.code}: ${p.message} (${p.hint})`);
}
// steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
// steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
