import type { Program } from "./ir.ts";
import { generateJs } from "../../targets/js/generator.ts";

export interface GenOptions {
  /** Base name for the generated unit, e.g. the program file name without extension. */
  name: string;
}

export type Generator = (ir: Program, opts: GenOptions) => string;

/** Registered code generators, by target name. */
export const generators: Record<string, Generator> = {
  js: generateJs,
};
