import type { Type } from "./types.ts";

/** Typed IR expression node (SPEC.md section 7.3). Every node carries its type in `t`. */
export type Expr =
  | { k: "lit"; t: Type; v: boolean | number | string }
  | { k: "list"; t: Type; items: Expr[] }
  | { k: "input" | "step" | "local"; t: Type; name: string }
  | { k: "field"; t: Type; obj: Expr; name: string }
  | { k: "index"; t: Type; obj: Expr; index: Expr }
  | { k: "to_double"; t: Type; arg: Expr }
  | { k: "unary"; t: Type; op: "!" | "neg"; arg: Expr }
  | { k: "binary"; t: Type; op: BinaryOp; l: Expr; r: Expr }
  | { k: "and" | "or" | "in"; t: Type; l: Expr; r: Expr }
  | { k: "cond"; t: Type; c: Expr; a: Expr; b: Expr }
  | { k: "map" | "filter" | "all" | "any"; t: Type; src: Expr; var: string; body: Expr }
  | { k: "sum" | "size"; t: Type; src: Expr };

export type BinaryOp = "+" | "-" | "*" | "/" | "%" | "<" | "<=" | ">" | ">=" | "==" | "!=";

export interface Field { name: string; type: Type }

export interface Program {
  jet_ir: 1;
  records: Record<string, Field[]>;
  inputs: { name: string; type: Type; default?: Expr }[];
  steps: { name: string; type: Type; expr: Expr }[];
  outputs: { name: string; type: Type }[];
}

export const IR_VERSION = 1;
