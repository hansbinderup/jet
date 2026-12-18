// Runs the signed-envelope cases (conformance/envelope/vectors.json) against the JavaScript
// runtime, with an Ed25519 verify hook built on node:crypto.
// Usage: node conformance/run-envelope-js.mjs [path/to/jet.js]
import { createPublicKey, verify as cryptoVerify } from "node:crypto";
import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const root = resolve(import.meta.dirname, "..");
const runtime = resolve(process.argv[2] ?? join(root, "dist/js/jet.js"));
const { loadEnvelope, JetError } = await import(pathToFileURL(runtime).href);
const { keys, cases } = JSON.parse(readFileSync(join(root, "conformance/envelope/vectors.json"), "utf8"));

const trusted = new Map(Object.entries(keys).map(([kid, raw]) => [kid, createPublicKey({ key: { kty: "OKP", crv: "Ed25519", x: raw }, format: "jwk" })]));
function verify(bytes, sig, header) {
  const key = trusted.get(header.kid);
  return header.alg === "ed25519" && key !== undefined && cryptoVerify(null, bytes, key, sig);
}

let failed = 0;
for (const c of cases) {
  let result;
  try {
    const { program } = await loadEnvelope(c.envelope, { ...c.options, verify });
    result = c.error ? `expected ${c.error}, but it loaded` : undefined;
    if (!result) {
      const got = JSON.stringify(program.evaluate(c.inputs));
      if (got !== JSON.stringify(c.outputs)) result = `expected ${JSON.stringify(c.outputs)}, got ${got}`;
    }
  } catch (e) {
    if (!(e instanceof JetError)) result = `threw ${e}`;
    else if (e.code !== c.error) result = `expected ${c.error ?? "success"}, got ${e.code}: ${e.message}`;
  }
  if (result) { failed++; console.log(`FAIL ${c.name}: ${result}`); }
}

// A verify hook is required, and anything but exactly `true` rejects.
const good = cases[0].envelope;
for (const [name, opts, code] of [
  ["no verify hook", {}, "TypeError"],
  ["verify returns a truthy non-boolean", { verify: () => 1 }, "bad_signature"],
  ["verify returns a Promise of false", { verify: async () => false }, "bad_signature"],
  ["verify throws", { verify: () => { throw new Error("hsm offline"); } }, "bad_signature"],
]) {
  try { await loadEnvelope(good, opts); failed++; console.log(`FAIL ${name}: loaded`); }
  catch (e) { if ((e.code ?? e.name) !== code) { failed++; console.log(`FAIL ${name}: got ${e.code ?? e.name}`); } }
}

const total = cases.length + 4;
console.log(`envelope: ${total - failed}/${total} passed`);
process.exit(failed ? 1 : 0);
