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

// ---------------------------------------------------------------- list helpers

const nonEmpty = (xs, what) => { if (xs.length === 0) fail(`${what}: empty list`); return xs; };
const count_ok = (n, what) => { if (n < 0) fail(`${what}: negative count ${n}`); return n; };
// Ascending order for numbers (NaN last) and strings (by code point).
const ascending = (a, b) => {
  if (typeof a === "string") return cmpStr(a, b);
  if (Number.isNaN(a)) return Number.isNaN(b) ? 0 : 1;
  if (Number.isNaN(b)) return -1;
  return a < b ? -1 : a > b ? 1 : 0;
};
const sorted = (xs) => [...xs].sort(ascending);
const unique = (xs) => [...new Set(xs)];
const extreme = (xs, what, pick) => nonEmpty(xs, what).reduce((m, x) => (Number.isNaN(m) || Number.isNaN(x) ? NaN : pick(m, x)));

// jet:op count
function count(xs, f) { return xs.reduce((n, x) => (f(x) ? n + 1 : n), 0); }
// jet:op first
function first(xs) { return nonEmpty(xs, "first()")[0]; }
// jet:op last
function last(xs) { return nonEmpty(xs, "last()")[xs.length - 1]; }
// jet:op reverse
function reverse(xs) { return [...xs].reverse(); }
// jet:op take
function take(xs, n) { return xs.slice(0, count_ok(n, "take()")); }
// jet:op skip
function skip(xs, n) { return xs.slice(count_ok(n, "skip()")); }

// jet:op sort_int
function sort_int(xs) { return sorted(xs); }
// jet:op sort_double
function sort_double(xs) { return sorted(xs); }
// jet:op sort_string
function sort_string(xs) { return sorted(xs); }
// jet:op sort_by
function sort_by(xs, f) {
  const keyed = xs.map((x) => [f(x), x]);
  keyed.sort((a, b) => ascending(a[0], b[0]));  // Array#sort is stable
  return keyed.map(([, x]) => x);
}

// jet:op distinct_bool
function distinct_bool(xs) { return unique(xs); }
// jet:op distinct_int
function distinct_int(xs) { return unique(xs); }
// jet:op distinct_double
function distinct_double(xs) { return unique(xs); }
// jet:op distinct_string
function distinct_string(xs) { return unique(xs); }

// jet:op avg_int
function avg_int(xs) { return nonEmpty(xs, "avg()").reduce((s, x) => s + x, 0) / xs.length; }
// jet:op avg_double
function avg_double(xs) { return nonEmpty(xs, "avg()").reduce((s, x) => s + x, 0) / xs.length; }

// jet:op min_list_int
function min_list_int(xs) { return extreme(xs, "min()", Math.min); }
// jet:op min_list_double
function min_list_double(xs) { return extreme(xs, "min()", Math.min); }
// jet:op max_list_int
function max_list_int(xs) { return extreme(xs, "max()", Math.max); }
// jet:op max_list_double
function max_list_double(xs) { return extreme(xs, "max()", Math.max); }

// jet:op join
function join(xs, sep) { return xs.join(sep); }

// ---------------------------------------------------------------- strings
// Positions and lengths count Unicode code points, not UTF-16 units.

const chars = (s) => [...s];
const cpIndex = (s, unitIndex) => (unitIndex < 0 ? -1 : chars(s.slice(0, unitIndex)).length);
const isSpace = (c) => c === " " || c === "\t" || c === "\n" || c === "\r" || c === "\f" || c === "\v";

// jet:op length
function length(s) { return chars(s).length; }
// jet:op upper
function upper(s) { return s.replace(/[a-z]+/g, (m) => m.toUpperCase()); }
// jet:op lower
function lower(s) { return s.replace(/[A-Z]+/g, (m) => m.toLowerCase()); }
// jet:op trim
function trim(s) {
  let a = 0, b = s.length;
  while (a < b && isSpace(s[a])) a++;
  while (b > a && isSpace(s[b - 1])) b--;
  return s.slice(a, b);
}
// jet:op contains
function contains(s, part) { return s.includes(part); }
// jet:op starts_with
function starts_with(s, prefix) { return s.startsWith(prefix); }
// jet:op ends_with
function ends_with(s, suffix) { return s.endsWith(suffix); }
// jet:op index_of
function index_of(s, part) { return cpIndex(s, s.indexOf(part)); }

// jet:op substring_from
function substring_from(s, start) { return substring(s, start, length(s)); }
// jet:op substring
function substring(s, start, end) {
  const cs = chars(s);
  if (start < 0 || end > cs.length || start > end) {
    fail(`substring(${start}, ${end}) out of range for a string of length ${cs.length}`);
  }
  return cs.slice(start, end).join("");
}

// jet:op replace
function replace(s, from, to) {
  if (from === "") fail("replace(): empty search string");
  return s.split(from).join(to);
}
// jet:op split
function split(s, sep) { return sep === "" ? chars(s) : s.split(sep); }

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

const DAY = 86400;
const MIN_TIME = -62167219200;  // 0000-01-01T00:00:00Z
const MAX_TIME = 253402300799;  // 9999-12-31T23:59:59Z
const fdiv = (a, b) => Math.floor(a / b);
const mod = (a, b) => a - b * fdiv(a, b);
const pad = (n, w) => String(n).padStart(w, "0");
const isLeap = (y) => y % 4 === 0 && (y % 100 !== 0 || y % 400 === 0);
const monthDays = (y, m) => [31, isLeap(y) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][m - 1];

function daysFromCivil(y, m, d) {
  y -= m <= 2 ? 1 : 0;
  const era = fdiv(y, 400), yoe = y - era * 400;
  const doy = fdiv(153 * (m + (m > 2 ? -3 : 9)) + 2, 5) + d - 1;
  const doe = yoe * 365 + fdiv(yoe, 4) - fdiv(yoe, 100) + doy;
  return era * 146097 + doe - 719468;
}

function civilFromDays(z) {
  z += 719468;
  const era = fdiv(z, 146097), doe = z - era * 146097;
  const yoe = fdiv(doe - fdiv(doe, 1460) + fdiv(doe, 36524) - fdiv(doe, 146096), 365);
  const doy = doe - (365 * yoe + fdiv(yoe, 4) - fdiv(yoe, 100));
  const mp = fdiv(5 * doy + 2, 153);
  const d = doy - fdiv(153 * mp + 2, 5) + 1, m = mp < 10 ? mp + 3 : mp - 9;
  return [yoe + era * 400 + (m <= 2 ? 1 : 0), m, d];
}

function civil(t, what) {
  if (t < MIN_TIME || t > MAX_TIME) fail(`${what}: time ${t} is outside years 0000-9999`);
  return civilFromDays(fdiv(t, DAY));
}

const ISO = /^(\d{4})-(\d{2})-(\d{2})(?:[T ](\d{2}):(\d{2})(?::(\d{2})(?:\.\d+)?)?(Z|[+-]\d{2}:\d{2})?)?$/;

// jet:op time_of_string
function time_of_string(s) {
  const m = ISO.exec(s);
  const bad = () => fail(`time('${s}'): not an ISO 8601 date such as 2026-12-18 or 2026-12-18T09:30:00Z`);
  if (!m) bad();
  const [y, mo, d, h = 0, mi = 0, sec = 0] = m.slice(1, 7).map((x) => (x === undefined ? undefined : Number(x)));
  if (mo < 1 || mo > 12 || d < 1 || d > monthDays(y, mo) || h > 23 || mi > 59 || sec > 59) bad();
  let offset = 0;
  if (m[7] && m[7] !== "Z") {
    const oh = Number(m[7].slice(1, 3)), om = Number(m[7].slice(4, 6));
    if (oh > 23 || om > 59) bad();
    offset = (m[7][0] === "-" ? -1 : 1) * (oh * 3600 + om * 60);
  }
  return daysFromCivil(y, mo, d) * DAY + h * 3600 + mi * 60 + sec - offset;
}

// jet:op date_of_time
function date_of_time(t) { const [y, m, d] = civil(t, "date()"); return `${pad(y, 4)}-${pad(m, 2)}-${pad(d, 2)}`; }
// jet:op datetime_of_time
function datetime_of_time(t) {
  const s = mod(t, DAY);
  return `${date_of_time(t)}T${pad(fdiv(s, 3600), 2)}:${pad(fdiv(s, 60) % 60, 2)}:${pad(s % 60, 2)}Z`;
}
// jet:op year
function year(t) { return civil(t, "year()")[0]; }
// jet:op month
function month(t) { return civil(t, "month()")[1]; }
// jet:op day
function day(t) { return civil(t, "day()")[2]; }
// jet:op hour
function hour(t) { return fdiv(mod(t, DAY), 3600); }
// jet:op minute
function minute(t) { return fdiv(mod(t, 3600), 60); }
// jet:op second
function second(t) { return mod(t, 60); }
// jet:op weekday
function weekday(t) { return mod(fdiv(t, DAY) + 3, 7) + 1; }  // 1970-01-01 was a Thursday
// jet:op add_days
function add_days(t, n) { return checkInt(t + checkInt(n * DAY)); }
// jet:op add_months
function add_months(t, n) {
  const [y, m, d] = civil(t, "add_months()");
  const total = y * 12 + (m - 1) + n, ny = fdiv(total, 12), nm = mod(total, 12) + 1;
  if (ny < 0 || ny > 9999) fail(`add_months(): result is outside years 0000-9999`);
  return daysFromCivil(ny, nm, Math.min(d, monthDays(ny, nm))) * DAY + mod(t, DAY);
}
// jet:op days_between
function days_between(a, b) { return fdiv(b, DAY) - fdiv(a, DAY); }

// ---------------------------------------------------------------- json

const isObject = (j) => typeof j === "object" && j !== null && !Array.isArray(j);
const kind = (j) => (j === null ? "null" : Array.isArray(j) ? "array" : typeof j === "object" ? "object" : typeof j);

// jet:op json_at
function json_at(j, i) {
  if (j === null) failMissing(`json [${i}]: got null`);
  if (!Array.isArray(j)) fail(`json [${i}]: expected an array, got ${kind(j)}`);
  if (i < 0 || i >= j.length) failMissing(`index ${i} out of range for list of size ${j.length}`);
  return j[i];
}

// jet:op json_key
function json_key(j, k) {
  if (j === null) failMissing(`json .${k}: got null`);
  if (!isObject(j)) fail(`json .${k}: expected an object, got ${kind(j)}`);
  if (!Object.prototype.hasOwnProperty.call(j, k)) failMissing(`json has no key '${k}'`);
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

// ---------------------------------------------------------------- ?? (fallback)

/** The left json value, or undefined if it is null or missing (JetMissing from a json access). */
function present(left) {
  try {
    const v = left();
    return v === null ? undefined : v;
  } catch (e) {
    if (e instanceof JetMissing) return undefined;
    throw e;
  }
}

// jet:op coalesce_json
function coalesce_json(left, right) { const v = present(left); return v === undefined ? right() : v; }
// jet:op coalesce_bool
function coalesce_bool(left, right) { const v = present(left); return v === undefined ? right() : json_as_bool(v); }
// jet:op coalesce_int
function coalesce_int(left, right) { const v = present(left); return v === undefined ? right() : json_as_int(v); }
// jet:op coalesce_double
function coalesce_double(left, right) { const v = present(left); return v === undefined ? right() : json_as_double(v); }
// jet:op coalesce_string
function coalesce_string(left, right) { const v = present(left); return v === undefined ? right() : json_as_string(v); }

// ---------------------------------------------------------------- math

/** A double that must become an int: finite and within the exact int range. */
function toInt(d, what) {
  if (!Number.isFinite(d) || !Number.isSafeInteger(d)) fail(`${what}: ${d} is out of range for int`);
  return d === 0 ? 0 : d;
}

// jet:op abs_int
function abs_int(a) { return checkInt(Math.abs(a)); }
// jet:op abs_double
function abs_double(a) { return Math.abs(a); }

// jet:op min_int
function min_int(a, b) { return Math.min(a, b); }
// jet:op min_double
function min_double(a, b) { return Math.min(a, b); }
// jet:op max_int
function max_int(a, b) { return Math.max(a, b); }
// jet:op max_double
function max_double(a, b) { return Math.max(a, b); }

// jet:op clamp_int
function clamp_int(x, lo, hi) {
  if (lo > hi) fail(`clamp: lo (${lo}) is greater than hi (${hi})`);
  return Math.min(Math.max(x, lo), hi);
}
// jet:op clamp_double
function clamp_double(x, lo, hi) {
  if (lo > hi) fail(`clamp: lo (${lo}) is greater than hi (${hi})`);
  return Math.min(Math.max(x, lo), hi);
}

/** Round half away from zero (Math.round rounds -2.5 to -2, the spec wants -3). */
const roundHalfAway = (x) => Math.sign(x) * Math.round(Math.abs(x));

// jet:op floor_to_int
function floor_to_int(x) { return toInt(Math.floor(x), "floor"); }
// jet:op ceil_to_int
function ceil_to_int(x) { return toInt(Math.ceil(x), "ceil"); }
// jet:op round_to_int
function round_to_int(x) { return toInt(roundHalfAway(x), "round"); }
// jet:op round_digits
function round_digits(x, n) {
  if (n < -15 || n > 15) fail(`round: ${n} decimal places is out of range (-15..15)`);
  const f = Math.pow(10, Math.abs(n));
  const r = n >= 0 ? roundHalfAway(x * f) / f : roundHalfAway(x / f) * f;
  return r === 0 ? 0 : r;
}

// jet:op pow_int
function pow_int(a, b) {
  if (b < 0) fail(`pow: negative exponent ${b} for int; use a double, e.g. pow(${a}.0, ${b})`);
  let r = 1;
  for (let base = a, e = b; e > 0; e = Math.floor(e / 2)) {
    if (e % 2 === 1) r = checkInt(r * base);
    if (e > 1) base = checkInt(base * base);
  }
  return r;
}
// jet:op pow_double
function pow_double(a, b) { return Math.pow(a, b); }

// jet:op sqrt_double
function sqrt_double(a) {
  if (a < 0) fail(`sqrt of negative number ${a}`);
  return Math.sqrt(a);
}

// ---------------------------------------------------------------- conversions

// jet:op int_of_int
function int_of_int(a) { return a; }
// jet:op int_of_double
function int_of_double(d) { return toInt(Math.trunc(d), "int"); }
// jet:op int_of_string
function int_of_string(s) {
  if (!/^[+-]?[0-9]+$/.test(s)) fail(`int: '${s}' is not an integer`);
  const v = Number(s);
  if (!Number.isSafeInteger(v)) fail(`int: '${s}' is out of range`);
  return v === 0 ? 0 : v;
}

// jet:op double_of_double
function double_of_double(d) { return d; }
// jet:op double_of_string
function double_of_string(s) {
  if (!/^[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?$/.test(s)) fail(`double: '${s}' is not a number`);
  const v = Number(s);
  if (!Number.isFinite(v)) fail(`double: '${s}' is out of range`);
  return v;
}

// jet:op string_of_bool
function string_of_bool(b) { return b ? "true" : "false"; }
// jet:op string_of_int
function string_of_int(i) { return String(i); }
// jet:op string_of_double
function string_of_double(d) {
  if (!Number.isFinite(d)) fail(`string: cannot convert ${d} to string`);
  return String(d);
}
// jet:op string_of_string
function string_of_string(s) { return s; }
