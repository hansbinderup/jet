// Tests for editor/completion.js. Part of npm run test:js.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { createCompleter } from "./completion.js";

const spec = JSON.parse(readFileSync(new URL("../spec/jet.spec.json", import.meta.url), "utf8"));
const completer = createCompleter(spec, { functions: { matches: { sig: "string, string -> bool", doc: "regex match" } } });

const RULE = {
  jet: "0.1",
  types: { Order: { price: "double", qty: "int", tags: "list<string>" } },
  inputs: { orders: "list<Order>", country: "string", data: "json", vip: "bool = false" },
  steps: { total: "orders.map(o => o.price * o.qty).sum()", tags: "orders.map(o => o.tags)", cur: "@" },
  outputs: ["total"],
};

/** Completes step `cur` with `expr` as its text; "|" marks the cursor. */
function at(expr) {
  const pos = expr.indexOf("|");
  const text = JSON.stringify(RULE, null, 2).replace('"@"', JSON.stringify(expr.replace("|", "")));
  const start = text.indexOf('"cur": "') + 8;
  return completer.complete(text, start + JSON.stringify(expr.slice(0, pos)).length - 2);
}
const labels = (r) => (r ? r.items.map((i) => i.label) : []);
const item = (r, label) => r.items.find((i) => i.label === label);

let failed = 0;
function test(name, fn) {
  try { fn(); console.log(`ok   ${name}`); } catch (e) { failed++; console.log(`FAIL ${name}\n     ${e.message}`); }
}

test("record fields of a lambda parameter", () => {
  assert.deepEqual(labels(at("orders.filter(o => o.|")).slice(0, 3), ["price", "qty", "tags"]);
});
test("list methods with the element type filled in", () => {
  const r = at("orders.|");
  assert.equal(item(r, "filter").detail, "filter(fn<Order, bool>) → list<Order>");
  assert.ok(!labels(r).includes("upper"), "string methods are not offered on a list");
});
test("types flow through steps and method chains", () => {
  assert.ok(labels(at("total.|")).includes("round"));
  assert.ok(labels(at("tags.first().|")).includes("join"));
  assert.ok(labels(at("tags.map(t => t.first().|")).includes("upper"));
  assert.deepEqual(labels(at("orders.filter(o => o.qty > 1).first().|")).slice(0, 3), ["price", "qty", "tags"]);
});
test("global call form and sort_by lambdas", () => {
  assert.equal(labels(at("map(orders, q => q.|"))[0], "price");
  assert.equal(labels(at("orders.sort_by(x => x.|)"))[0], "price");
});
test("prefix filters and the replace range covers the whole word", () => {
  const r = at("country.su|bstr");
  assert.deepEqual(labels(r), ["substring"]);
  const text = JSON.stringify(RULE, null, 2).replace('"@"', '"country.substr"');
  assert.equal(text.slice(r.from, r.to), "substr");
  assert.equal(item(r, "substring").insert, "substring()");
  assert.equal(item(r, "substring").caret, "substring(".length);
});
test("host functions are offered", () => {
  assert.ok(labels(at("country.ma|")).includes("matches"));
});
test("json values offer json methods", () => {
  assert.ok(labels(at("data.items.|")).includes("as_list"));
});
test("names: inputs, steps and parameters, but not the step itself", () => {
  const names = labels(at("|"));
  for (const n of ["orders", "country", "total", "if"]) assert.ok(names.includes(n), n);
  assert.ok(!names.includes("cur"));
  assert.ok(labels(at("orders.map(o => |")).includes("o"));
  assert.equal(item(at("to|"), "total").detail, "double");
});
test("nothing inside string literals", () => {
  assert.equal(at("'abc|"), null);
});
test("types in inputs and records", () => {
  const text = '{"types": {"Order": {"qty": "int"}}, "inputs": {"a": "li"}}';
  const r = completer.complete(text, text.indexOf('li"') + 2);
  assert.deepEqual(labels(r), ["list"]);
  assert.equal(r.items[0].insert, "list<>");
  const r2 = completer.complete(text, text.indexOf('"int"') + 1);
  assert.ok(labels(r2).includes("Order"));
});
test("top-level keys and outputs", () => {
  const text = '{"jet": "0.1", "st';
  assert.deepEqual(labels(completer.complete(text, text.length)), ["steps"]);
  const t2 = '{"inputs": {"a": "int"}, "steps": {"b": "a + 1"}, "outputs": ["b", ""]}';
  assert.deepEqual(labels(completer.complete(t2, t2.lastIndexOf('"') )), ["a"]);
});
test("escaped JSON strings map back to raw offsets", () => {
  const text = '{"inputs": {"s": "string"}, "steps": {"x": "s == \\"a\\" && s.up"}}';
  const r = completer.complete(text, text.indexOf('s.up') + 4);
  assert.equal(text.slice(r.from, r.to), "up");
});
test("a single expression outside a rule file", () => {
  const r = completer.completeExpression("orders.f", 8, { types: { Order: { qty: "int" } }, inputs: { orders: "list<Order>" } });
  assert.deepEqual(labels(r), ["filter", "first"]);
});
test("never throws on broken text", () => {
  const text = JSON.stringify(RULE);
  for (let cut = 0; cut <= text.length; cut += 7) {
    const t = text.slice(0, cut);
    for (let p = 0; p <= t.length; p += 5) completer.complete(t, p);
  }
  for (const e of ["((((", "a.b(c => d.", "if then else .", "[1, 'a'].", "x => =>", ").(]"]) completer.completeExpression(e, e.length, RULE);
});

if (failed) { console.log(`${failed} completion test(s) failed`); process.exit(1); }
