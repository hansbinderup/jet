// Host functions registered by the sandbox. A real app registers its own, e.g. a
// regex helper or an HTTP fetch; see "Host functions" in SPEC.md.
// Each entry: signature (Jet type syntax), a short description, and the function,
// which receives its arguments as an array of JSON values.

const FORECASTS = {
  aarhus: {
    source: "sandbox canned data",
    daily: [
      { date: "2026-12-18", max_c: 4.5, rain_mm: 0.2 },
      { date: "2026-12-19", max_c: 6.0, rain_mm: 3.1 },
      { date: "2026-12-20", max_c: 3.0, rain_mm: 0.0 },
    ],
  },
  lisbon: {
    source: "sandbox canned data",
    daily: [
      { date: "2026-12-18", max_c: 16.5, rain_mm: 0.0 },
      { date: "2026-12-19", max_c: 17.0, rain_mm: 0.0 },
      { date: "2026-12-20", max_c: 15.5, rain_mm: 4.0 },
    ],
  },
};

export const SANDBOX_FUNCTIONS = {
  matches: {
    sig: "string, string -> bool",
    doc: "true if the string matches the regular expression",
    fn: ([s, re]) => new RegExp(re).test(s),
  },
  length: {
    sig: "string -> int",
    doc: "number of characters",
    fn: ([s]) => [...s].length,
  },
  upper: {
    sig: "string -> string",
    doc: "the string in upper case",
    fn: ([s]) => s.toUpperCase(),
  },
  round: {
    sig: "double, int -> double",
    doc: "round to the given number of decimals",
    fn: ([x, d]) => Math.round(x * 10 ** d) / 10 ** d,
  },
  fetch: {
    sig: "string -> json",
    doc: "pretend HTTP GET; ?city=aarhus or lisbon returns a canned forecast",
    fn: ([url]) => {
      const city = /[?&]city=([^&]*)/.exec(url)?.[1]?.toLowerCase();
      return structuredClone(FORECASTS[city] ?? { error: `no forecast for '${city ?? url}'` });
    },
  },
};
