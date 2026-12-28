// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the JavaScript runtime.
import { Program, JetRuntimeError, validate } from "../../../dist/js/jet.js";

const functions = {
  limit: { sig: "double, double, double -> double", fn: ([x, lo, hi]) => (x < lo ? lo : x > hi ? hi : x) },
  count_keys: { sig: "json -> int", fn: ([j]) => (j !== null && typeof j === "object" ? Object.keys(j).length : 0) },
  echo: { sig: "json -> json", fn: ([j]) => j },
  bad_result: { sig: "int -> int", fn: () => "oops" },
  boom: { sig: "int -> int", fn: () => { throw new Error("boom"); } },
};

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
