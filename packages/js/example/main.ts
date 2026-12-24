// A tiny app that consumes the packed npm package, used by CI to check the
// package installs, imports and type-checks. See .github/workflows/ci.yml.
import { Program, validate, JetError, VERSION, type Problem } from "@jet-lang/runtime";

const rules = new Program({
  jet: VERSION,
  inputs: { total: "double", is_member: "bool = false" },
  steps: { fee: "if is_member || total >= 500 then 0 else 39" },
  outputs: ["fee"],
});
const out = rules.evaluate({ total: 120 });
if (out.fee !== 39) throw new Error(`expected fee 39, got ${JSON.stringify(out)}`);

const names: string[] = [...rules.inputNames, ...rules.outputNames];
if (names.join() !== "total,is_member,fee") throw new Error(`unexpected names ${names}`);
if (rules.evaluate('{"total": 500}').fee !== 0) throw new Error("expected fee 0 from JSON text");

const problems: Problem[] = validate({ jet: VERSION, steps: { a: "b + 1" }, outputs: ["a"] });
if (problems[0]?.code !== "unknown_name") throw new Error(`unexpected problems ${JSON.stringify(problems)}`);

try {
  new Program("{");
  throw new Error("expected a JetError");
} catch (e) {
  if (!(e instanceof JetError)) throw e;
}
console.log("@jet-lang/runtime package OK", out);
