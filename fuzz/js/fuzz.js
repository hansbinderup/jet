// Jazzer.js harness for the JavaScript runtime. Checks the contract every runtime shares
// (fuzz/README.md):
//   1. validate() never throws, whatever the bytes.
//   2. new Program() throws only JetError.
//   3. validate() reports no problems exactly when new Program() succeeds.
//   4. evaluate() throws only JetRuntimeError.
import { Program, JetError, JetRuntimeError, validate } from "../../dist/js/jet.js";

class FuzzBug extends Error {}

// The same host functions in every harness, so programs that call them load everywhere.
const functions = {
  limit: { sig: "double, double, double -> double", fn: ([x, lo, hi]) => Math.min(Math.max(x, lo), hi) },
  count_keys: { sig: "json -> int", fn: ([j]) => Object.keys(j).length },
  bad_result: { sig: "int -> int", fn: () => "oops" },
  boom: { sig: "int -> int", fn: () => { throw new Error("boom"); } },
};

const decoder = new TextDecoder("utf-8", { fatal: false });

export function fuzz(data) {
  const nul = data.indexOf(0);
  const text = decoder.decode(nul < 0 ? data : data.subarray(0, nul));
  const inputsText = nul < 0 ? "{}" : decoder.decode(data.subarray(nul + 1));

  let problems;
  try {
    problems = validate(text, { functions });
  } catch (e) {
    throw new FuzzBug(`validate threw: ${e?.stack ?? e}`);
  }

  let program;
  try {
    // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
    program = new Program(text, { functions, maxWork: 100_000 });
  } catch (e) {
    if (!(e instanceof JetError)) throw new FuzzBug(`new Program() threw something other than JetError: ${e?.stack ?? e}`);
    if (problems.length === 0) throw new FuzzBug(`new Program() failed but validate found no problems: ${e.message}`);
    return;
  }
  if (problems.length) throw new FuzzBug(`validate found problems but new Program() succeeded: ${problems[0].message}`);

  let inputs;
  try {
    inputs = JSON.parse(inputsText);
  } catch {
    return;
  }
  try {
    program.evaluate(inputs);
  } catch (e) {
    if (!(e instanceof JetRuntimeError)) throw new FuzzBug(`evaluate threw something other than JetRuntimeError: ${e?.stack ?? e}`);
  }
}
