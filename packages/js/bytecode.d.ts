// Type declarations for bytecode.js, the optional compiler to micro-jet bytecode.
// Kept by hand next to langs/js/bytecode.js.in: update both together.
import type { Options, ProgramSource } from "./jet.js";

/** The features of the micro-jet build a rule is compiled for: its MICROJET_* flags. */
export interface Target {
  doubles: boolean;
  strings: boolean;
  lists: boolean;
  dates: boolean;
  hostFunctions: boolean;
}

/** micro-jet's presets: MICROJET_PRESET_FULL, _NUMERIC and _MINIMAL. */
export const TARGETS: { readonly full: Readonly<Target>; readonly numeric: Readonly<Target>; readonly minimal: Readonly<Target> };

export interface BytecodeOptions extends Options {
  /** The device's features; leave out the ones it has to start from TARGETS.full. */
  target?: Partial<Target>;
}

/**
 * Compiles a program to micro-jet bytecode, for microjet_load_bytecode on a device. Throws
 * JetError like `new Program` for a program with problems, and with the code "unsupported" for
 * one the target can't run. Pass the JSON text to record its hash in the bytecode.
 */
export function toBytecode(source: ProgramSource, options?: BytecodeOptions): Uint8Array;
