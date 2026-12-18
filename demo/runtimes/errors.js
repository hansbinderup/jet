import { readFileSync } from "node:fs";
import { Program, JetError, JetRuntimeError } from "@jet-lang/runtime";

// A broken rule fails when it loads, so it can be rejected on upload.
try {
  new Program(readFileSync("typo.jet.json", "utf8"));
} catch (e) {
  if (!(e instanceof JetError)) throw e;
  console.log(`rejected: ${e.message}`);   // rejected: steps.fee, column 4: unknown name 'totl'
}

// A valid rule can still fail on bad input while it runs.
const split = new Program(readFileSync("split.jet.json", "utf8"));
console.log(JSON.stringify(split.evaluate({ bill: 100, people: 4 })));   // {"share":25}
try {
  split.evaluate({ bill: 100, people: 0 });
} catch (e) {
  if (!(e instanceof JetRuntimeError)) throw e;
  console.log(`failed: ${e.message}`);     // failed: division by zero
}
