/** Untyped syntax tree produced by the parser. `pos` is the column of the node's first token. */
export type Ast =
  | { k: "int"; v: number; pos: number }
  | { k: "double"; v: number; pos: number }
  | { k: "string"; v: string; pos: number }
  | { k: "bool"; v: boolean; pos: number }
  | { k: "list"; items: Ast[]; pos: number }
  | { k: "name"; name: string; pos: number }
  | { k: "member"; obj: Ast; name: string; pos: number }
  | { k: "call"; obj: Ast; name: string; args: Arg[]; pos: number }
  | { k: "index"; obj: Ast; index: Ast; pos: number }
  | { k: "unary"; op: "!" | "-"; arg: Ast; pos: number }
  | { k: "binary"; op: string; l: Ast; r: Ast; pos: number }
  | { k: "cond"; c: Ast; a: Ast; b: Ast; pos: number };

export type Arg = { k: "lambda"; param: string; body: Ast; pos: number } | Ast;
