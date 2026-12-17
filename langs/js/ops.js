// JavaScript implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it with the arguments in signature order:
//
//   bool -> boolean   int, double -> number   string -> string   list<T> -> array
//   json -> any JSON value (null, boolean, number, string, array, object)
//   lazy right-hand side -> a function returning the value
//   fn<T, R> -> a function taking one element
//
// Untagged helpers are fine. Everything here is private to the runtime.
// jet:ide-only:begin
import { fail } from "./support.js";
// jet:ide-only:end

// ---------------------------------------------------------------- helpers

/** ints are exact only up to 2^53 in JS; anything beyond is an overflow. */
function checkInt(v) {
  if (!Number.isSafeInteger(v)) fail("integer overflow");
  return v === 0 ? 0 : v; // no -0
}

/** Compare by Unicode code point (not UTF-16 unit), as the spec requires. */
function cmpStr(a, b) {
  const x = [...a], y = [...b], n = Math.min(x.length, y.length);
  for (let i = 0; i < n; i++) {
    const d = x[i].codePointAt(0) - y[i].codePointAt(0);
    if (d !== 0) return d;
  }
  return x.length - y.length;
}

const member = (x, xs) => xs.some((y) => y === x);

// ---------------------------------------------------------------- logic

// jet:op logical_or
function logical_or(a, b) { return a || b(); }
// jet:op logical_and
function logical_and(a, b) { return a && b(); }
// jet:op logical_not
function logical_not(a) { return !a; }

// ---------------------------------------------------------------- equality and order

// jet:op eq_bool
function eq_bool(a, b) { return a === b; }
// jet:op eq_int
function eq_int(a, b) { return a === b; }
// jet:op eq_double
function eq_double(a, b) { return a === b; }
// jet:op eq_string
function eq_string(a, b) { return a === b; }

// jet:op ne_bool
function ne_bool(a, b) { return a !== b; }
// jet:op ne_int
function ne_int(a, b) { return a !== b; }
// jet:op ne_double
function ne_double(a, b) { return a !== b; }
// jet:op ne_string
function ne_string(a, b) { return a !== b; }

// jet:op lt_int
function lt_int(a, b) { return a < b; }
// jet:op lt_double
function lt_double(a, b) { return a < b; }
// jet:op lt_string
function lt_string(a, b) { return cmpStr(a, b) < 0; }

// jet:op le_int
function le_int(a, b) { return a <= b; }
// jet:op le_double
function le_double(a, b) { return a <= b; }
// jet:op le_string
function le_string(a, b) { return cmpStr(a, b) <= 0; }

// jet:op gt_int
function gt_int(a, b) { return a > b; }
// jet:op gt_double
function gt_double(a, b) { return a > b; }
// jet:op gt_string
function gt_string(a, b) { return cmpStr(a, b) > 0; }

// jet:op ge_int
function ge_int(a, b) { return a >= b; }
// jet:op ge_double
function ge_double(a, b) { return a >= b; }
// jet:op ge_string
function ge_string(a, b) { return cmpStr(a, b) >= 0; }

// jet:op in_bool
function in_bool(x, xs) { return member(x, xs); }
// jet:op in_int
function in_int(x, xs) { return member(x, xs); }
// jet:op in_double
function in_double(x, xs) { return member(x, xs); }
// jet:op in_string
function in_string(x, xs) { return member(x, xs); }

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
function add_int(a, b) { return checkInt(a + b); }
// jet:op add_double
function add_double(a, b) { return a + b; }
// jet:op concat_string
function concat_string(a, b) { return a + b; }
// jet:op concat_list
function concat_list(a, b) { return a.concat(b); }

// jet:op sub_int
function sub_int(a, b) { return checkInt(a - b); }
// jet:op sub_double
function sub_double(a, b) { return a - b; }

// jet:op mul_int
function mul_int(a, b) { return checkInt(a * b); }
// jet:op mul_double
function mul_double(a, b) { return a * b; }

// jet:op div_int
function div_int(a, b) {
  if (b === 0) fail("division by zero");
  return checkInt(Math.trunc(a / b));
}
// jet:op div_double
function div_double(a, b) { return a / b; }

// jet:op mod_int
function mod_int(a, b) {
  if (b === 0) fail("modulo by zero");
  return checkInt(a % b);
}
// jet:op mod_double
function mod_double(a, b) { return a % b; }

// jet:op neg_int
function neg_int(a) { return checkInt(-a); }
// jet:op neg_double
function neg_double(a) { return -a; }

// ---------------------------------------------------------------- lists

// jet:op index
function index(xs, i) {
  if (i < 0 || i >= xs.length) fail(`index ${i} out of range for list of size ${xs.length}`);
  return xs[i];
}

// jet:op size
function size(xs) { return xs.length; }

// jet:op sum_int
function sum_int(xs) { return xs.reduce((s, x) => checkInt(s + x), 0); }
// jet:op sum_double
function sum_double(xs) { return xs.reduce((s, x) => s + x, 0); }

// jet:op map
function map(xs, f) { return xs.map(f); }
// jet:op filter
function filter(xs, f) { return xs.filter(f); }
// jet:op all
function all(xs, f) { return xs.every(f); }
// jet:op any
function any(xs, f) { return xs.some(f); }

// ---------------------------------------------------------------- json

const isObject = (j) => typeof j === "object" && j !== null && !Array.isArray(j);
const kind = (j) => (j === null ? "null" : Array.isArray(j) ? "array" : typeof j === "object" ? "object" : typeof j);

// jet:op json_at
function json_at(j, i) {
  if (!Array.isArray(j)) fail(`json [${i}]: expected an array, got ${kind(j)}`);
  return index(j, i);
}

// jet:op json_key
function json_key(j, k) {
  if (!isObject(j)) fail(`json .${k}: expected an object, got ${kind(j)}`);
  if (!Object.prototype.hasOwnProperty.call(j, k)) fail(`json has no key '${k}'`);
  return j[k];
}

// jet:op size_json
function size_json(j) {
  if (Array.isArray(j)) return j.length;
  if (isObject(j)) return Object.keys(j).length;
  return fail(`json size(): expected an array or object, got ${kind(j)}`);
}

// jet:op json_get
function json_get(j, k) {
  if (!isObject(j)) fail(`json get('${k}'): expected an object, got ${kind(j)}`);
  return Object.prototype.hasOwnProperty.call(j, k) ? j[k] : null;
}

// jet:op json_has
function json_has(j, k) { return isObject(j) && Object.prototype.hasOwnProperty.call(j, k); }

// jet:op json_keys
function json_keys(j) {
  if (!isObject(j)) fail(`json keys(): expected an object, got ${kind(j)}`);
  return Object.keys(j).sort(cmpStr);
}

// jet:op json_is_null
function json_is_null(j) { return j === null; }

// jet:op json_as_bool
function json_as_bool(j) { return typeof j === "boolean" ? j : fail(`json as_bool(): got ${kind(j)}`); }

// jet:op json_as_int
function json_as_int(j) { return Number.isSafeInteger(j) ? j : fail(`json as_int(): got ${typeof j === "number" ? j : kind(j)}`); }

// jet:op json_as_double
function json_as_double(j) { return typeof j === "number" ? j : fail(`json as_double(): got ${kind(j)}`); }

// jet:op json_as_string
function json_as_string(j) { return typeof j === "string" ? j : fail(`json as_string(): got ${kind(j)}`); }

// jet:op json_as_list
function json_as_list(j) { return Array.isArray(j) ? j : fail(`json as_list(): got ${kind(j)}`); }
