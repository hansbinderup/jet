// Type declarations for jet.js, the Jet runtime for JavaScript.
// Kept by hand next to langs/js/jet.js.in: update both together.

/** The Jet language version a program must declare as its "jet" field, e.g. "0.1". */
export const VERSION: string;

/** Any JSON value: what inputs, outputs and host functions exchange. */
export type JsonValue = null | boolean | number | string | JsonValue[] | { [key: string]: JsonValue };

/** A Jet program: a parsed object or its JSON text. */
export type ProgramSource = string | { [key: string]: unknown };

/** Functions the app registers so rules can call them, e.g. `email.matches('...')`. */
export class Functions {
  constructor();
  /**
   * Registers a function, or replaces the one registered with that name. Returns this, so calls chain.
   * Throws JetError (code "invalid_function") for a name that is built in or not a name, or a bad signature.
   * @param sig Typed signature, e.g. "string, string -> bool". Record types in it are checked when rules load.
   * @param fn Receives the arguments as an array of JSON values and returns JSON of the result type.
   */
  add(name: string, sig: string, fn: (args: JsonValue[]) => JsonValue): this;
}

export interface Options {
  /** Host functions callable from the rules. */
  functions?: Functions;
}

/** One problem found while loading, in the same shape as every other runtime. */
export interface Problem {
  /** Stable category, see SPEC.md "Validation", e.g. "unknown_name". */
  code: string;
  message: string;
  /** Where in the program, e.g. "steps.total". */
  path: string;
  /** 1-based position in the expression, when the problem has one. */
  line?: number;
  column?: number;
  /** A "did you mean" suggestion, when there is one. */
  hint?: string;
}

/** The program is invalid: syntax, unknown name, type mismatch, cycle, ... */
export class JetError extends Error {
  name: "JetError";
  code: string;
  /** 0-based offset in the expression, when known. */
  pos?: number;
  path?: string;
  line?: number;
  column?: number;
  hint?: string;
  /** Every problem in the program; this error is the first of them. */
  problems?: JetError[];
}

/** Evaluation failed: bad input, division by zero, index out of range, a host function threw. */
export class JetRuntimeError extends Error {
  name: "JetRuntimeError";
}

/** A loaded, type-checked program. Immutable, so one instance can be evaluated many times. */
export class Program {
  /** Parses and checks the rules. Throws JetError if they are invalid. */
  constructor(source: ProgramSource, options?: Options);
  /** Names of the declared inputs, in declaration order. */
  readonly inputNames: string[];
  /** Names of the outputs, in the order the program lists them. */
  readonly outputNames: string[];
  /** Evaluates with an inputs object, or its JSON text, and returns the outputs object. Throws JetRuntimeError. */
  evaluate(inputs: Record<string, JsonValue> | string): Record<string, JsonValue>;
}

/** Checks a program and returns every problem instead of throwing. Empty when the rules load. */
export function validate(source: ProgramSource, options?: Options): Problem[];
