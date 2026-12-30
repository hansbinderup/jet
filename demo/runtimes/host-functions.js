import { readFileSync } from "node:fs";
import { Functions, Program } from "@jet-lang/runtime";

// The app supplies matches(text, regex). Arguments arrive as an array.
const functions = new Functions()
  .add("matches", "string, string -> bool", ([text, re]) => new RegExp(re).test(text));

// Signatures are checked when the rule loads, before anything runs: a mismatch
// is a load error, like any other mistake in the rule (see Handle errors).
const rules = new Program(readFileSync("signup.jet.json", "utf8"), { functions });

const ok = rules.evaluate({ email: " Ada@Example.com ", username: "ada_l" });
console.log(JSON.stringify(ok));    // {"valid":true,"email_ok":true,"username_ok":true}

const bad = rules.evaluate({ email: "ada@example", username: "Ada L" });
console.log(JSON.stringify(bad));   // {"valid":false,"email_ok":false,"username_ok":false}
