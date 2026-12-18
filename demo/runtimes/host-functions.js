import { readFileSync } from "node:fs";
import { Program, JetError, JetRuntimeError } from "@jet-lang/runtime";

// The app supplies matches(text, regex). Arguments arrive as an array.
const functions = {
  matches: { sig: "string, string -> bool", fn: ([text, re]) => new RegExp(re).test(text) },
};

try {
  // Signatures are checked when the rule loads, before anything runs.
  const rules = new Program(readFileSync("signup.jet.json", "utf8"), { functions });

  const ok = rules.evaluate({ email: " Ada@Example.com ", username: "ada_l" });
  console.log(JSON.stringify(ok));    // {"valid":true,"email_ok":true,"username_ok":true}

  const bad = rules.evaluate({ email: "ada@example", username: "Ada L" });
  console.log(JSON.stringify(bad));   // {"valid":false,"email_ok":false,"username_ok":false}
} catch (e) {
  if (!(e instanceof JetError || e instanceof JetRuntimeError)) throw e;
  console.error(e.message);   // a rule that fails to load, or inputs that fail to evaluate
}
