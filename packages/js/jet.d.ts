// Type declarations for jet.js, the Jet runtime for JavaScript.
// Kept by hand next to langs/js/jet.js.in: update both together.

/** The Jet language version a program must declare as its "jet" field, e.g. "0.1". */
export const VERSION: string;

/** Any JSON value: what inputs, outputs and host functions exchange. */
export type JsonValue = null | boolean | number | string | JsonValue[] | { [key: string]: JsonValue };

/** A Jet program: a parsed object or its JSON text. */
export type ProgramSource = string | { [key: string]: unknown };

/** A function the app registers so rules can call it, e.g. `email.matches('...')`. */
export interface HostFunction {
  /** Typed signature, e.g. "string, string -> bool". Checked when the rules load. */
  sig: string;
  /** Receives the arguments as an array of JSON values and returns JSON of the result type. */
  fn: (args: JsonValue[]) => JsonValue;
}

export interface Options {
  /** Host functions callable from the rules, keyed by name. Can't replace a built-in. */
  functions?: Record<string, HostFunction>;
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
  /** Evaluates with an inputs object and returns the outputs object. Throws JetRuntimeError. */
  evaluate(inputs: Record<string, JsonValue>): Record<string, JsonValue>;
}

/** Checks a program and returns every problem instead of throwing. Empty when the rules load. */
export function validate(source: ProgramSource, options?: Options): Problem[];

/** Header inside a signed envelope. Signed together with the program. */
export interface EnvelopeHeader {
  /** Signature algorithm, e.g. "ed25519". Jet only passes it on to your hooks. */
  alg: string;
  /** Which key signed it, so devices can rotate keys. */
  kid: string;
  /** Name of the rule set, checked against `LoadEnvelopeOptions.program`. */
  program?: string;
  /** Integer version, checked against `LoadEnvelopeOptions.minVersion` (rollback protection). */
  version?: number;
  [key: string]: JsonValue | undefined;
}

/** A signed Jet program, as sent to devices. Experimental. */
export interface Envelope {
  jet_envelope: 1;
  /** base64url of the header JSON. */
  protected: string;
  /** base64url of the program JSON. */
  payload: string;
  /** base64url signature over the ASCII bytes of `protected + "." + payload`. */
  sig: string;
}

export interface LoadEnvelopeOptions extends Options {
  /**
   * Required. Checks `sig` over `bytes` with the key named by `header.kid`. Return exactly
   * `true` (or a Promise of it) to accept; anything else, or a throw, rejects the envelope.
   */
  verify: (bytes: Uint8Array, sig: Uint8Array, header: EnvelopeHeader) => boolean | Promise<boolean>;
  /** Refuse envelopes whose `header.program` is different. */
  program?: string;
  /** Refuse envelopes whose `header.version` is lower. */
  minVersion?: number;
  /** Largest payload accepted, in bytes. Default 1 MiB. */
  maxBytes?: number;
}

/**
 * Checks the signature, then loads the program inside. Rejects with a JetError whose code is
 * "invalid_envelope", "bad_signature", "wrong_program", "old_version", or a load error code.
 */
export function loadEnvelope(envelope: Envelope | string, options: LoadEnvelopeOptions): Promise<{ program: Program; header: EnvelopeHeader }>;

/** Checks and signs a program into an envelope (server side). `sign` returns the signature bytes. */
export function createEnvelope(
  source: ProgramSource,
  header: EnvelopeHeader,
  sign: (bytes: Uint8Array, header: EnvelopeHeader) => Uint8Array | Promise<Uint8Array>,
): Promise<Envelope>;
