// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the JavaScript runtime.
import { Functions, Program, JetRuntimeError, validate } from "../../../dist/js/jet.js";

const functions = new Functions()
  .add("limit", "double, double, double -> double", ([x, lo, hi]) => (x < lo ? lo : x > hi ? hi : x))
  .add("count_keys", "json -> int", ([j]) => (j !== null && typeof j === "object" ? Object.keys(j).length : 0))
  .add("echo", "json -> json", ([j]) => j)
  .add("bad_result", "int -> int", () => "oops")
  .add("boom", "int -> int", () => { throw new Error("boom"); });

// Notes when a power is rounded: see "inexact" in compare.py.
let inexact = false;
const pow = Math.pow;
Math.pow = (a, b) => {
  const r = pow(a, b);
  // A rounded one can come out whole too: only a whole number to a whole power is exact by itself.
  const exact = Number.isInteger(a) && Number.isInteger(b) && b >= 0 && Number.isSafeInteger(r);
  if (Number.isFinite(r) && !exact) inexact = true;
  return r;
};

function run(program, inputs) {
  inexact = false;
  try {
    const problems = validate(program, { functions });
    if (problems.length) return { problems };
    return { outputs: new Program(program, { functions }).evaluate(inputs) };
  } catch (e) {
    return e instanceof JetRuntimeError ? { error: e.message } : { crash: String(e?.stack ?? e) };
  }
}

// readline would also end a line at U+2028, which JSON text may contain, so split by hand.
let rest = "";
process.stdin.setEncoding("utf8");
process.stdin.on("data", (chunk) => {
  const lines = (rest + chunk).split("\n");
  rest = lines.pop();
  process.stdout.write(lines.map((line) => JSON.stringify({ ...run(...line.split("\t")), inexact }) + "\n").join(""));
});
