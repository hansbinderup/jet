import type { Arg, Ast } from "./ast.ts";
import { JetError } from "./errors.ts";
import { type Token, tokenize } from "./lexer.ts";

const REL_OPS = new Set(["==", "!=", "<", "<=", ">", ">=", "in"]);

/** Parse one Jet expression string into an untyped AST. Grammar: SPEC.md section 3. */
export function parseExpression(src: string): Ast {
  return new Parser(tokenize(src)).parseAll();
}

class Parser {
  private i = 0;
  private readonly toks: Token[];
  constructor(toks: Token[]) {
    this.toks = toks;
  }

  parseAll(): Ast {
    const e = this.expr();
    const t = this.peek();
    if (t.kind !== "eof") throw new JetError(`unexpected '${t.text}'`, t.pos);
    return e;
  }

  private peek(offset = 0): Token {
    return this.toks[Math.min(this.i + offset, this.toks.length - 1)];
  }
  private next(): Token {
    return this.toks[this.i++];
  }
  private is(text: string): boolean {
    const t = this.peek();
    return (t.kind === "op" || t.kind === "keyword") && t.text === text;
  }
  private accept(text: string): boolean {
    if (this.is(text)) { this.i++; return true; }
    return false;
  }
  private expect(text: string): Token {
    const t = this.peek();
    if (!this.is(text)) throw new JetError(`expected '${text}' but found '${t.text}'`, t.pos);
    return this.next();
  }

  private expr(): Ast {
    const t = this.peek();
    if (this.accept("if")) {
      const c = this.expr();
      this.expect("then");
      const a = this.expr();
      this.expect("else");
      const b = this.expr();
      return { k: "cond", c, a, b, pos: t.pos };
    }
    const c = this.or();
    if (this.accept("?")) {
      const a = this.expr();
      this.expect(":");
      const b = this.expr();
      return { k: "cond", c, a, b, pos: c.pos };
    }
    return c;
  }

  private or(): Ast {
    let l = this.and();
    while (this.is("||")) {
      this.next();
      l = { k: "binary", op: "||", l, r: this.and(), pos: l.pos };
    }
    return l;
  }

  private and(): Ast {
    let l = this.rel();
    while (this.is("&&")) {
      this.next();
      l = { k: "binary", op: "&&", l, r: this.rel(), pos: l.pos };
    }
    return l;
  }

  private rel(): Ast {
    const l = this.add();
    const t = this.peek();
    if ((t.kind === "op" || t.kind === "keyword") && REL_OPS.has(t.text)) {
      this.next();
      const r = this.add();
      const t2 = this.peek();
      if ((t2.kind === "op" || t2.kind === "keyword") && REL_OPS.has(t2.text)) {
        throw new JetError(`comparison operators do not chain; use parentheses or &&`, t2.pos);
      }
      return { k: "binary", op: t.text, l, r, pos: l.pos };
    }
    return l;
  }

  private add(): Ast {
    let l = this.mul();
    while (this.is("+") || this.is("-")) {
      const op = this.next().text;
      l = { k: "binary", op, l, r: this.mul(), pos: l.pos };
    }
    return l;
  }

  private mul(): Ast {
    let l = this.unary();
    while (this.is("*") || this.is("/") || this.is("%")) {
      const op = this.next().text;
      l = { k: "binary", op, l, r: this.unary(), pos: l.pos };
    }
    return l;
  }

  private unary(): Ast {
    const t = this.peek();
    if (this.accept("!")) return { k: "unary", op: "!", arg: this.unary(), pos: t.pos };
    if (this.accept("-")) return { k: "unary", op: "-", arg: this.unary(), pos: t.pos };
    return this.postfix();
  }

  private postfix(): Ast {
    let e = this.primary();
    for (;;) {
      if (this.accept(".")) {
        const name = this.next();
        if (name.kind !== "ident") throw new JetError(`expected a name after '.' but found '${name.text}'`, name.pos);
        if (this.is("(")) {
          e = { k: "call", obj: e, name: name.text, args: this.callArgs(), pos: name.pos };
        } else {
          e = { k: "member", obj: e, name: name.text, pos: name.pos };
        }
      } else if (this.is("[")) {
        const t = this.next();
        const index = this.expr();
        this.expect("]");
        e = { k: "index", obj: e, index, pos: t.pos };
      } else {
        return e;
      }
    }
  }

  private callArgs(): Arg[] {
    this.expect("(");
    const args: Arg[] = [];
    if (this.accept(")")) return args;
    do {
      const t = this.peek();
      if (t.kind === "ident" && this.peek(1).kind === "op" && this.peek(1).text === "=>") {
        this.i += 2;
        args.push({ k: "lambda", param: t.text, body: this.expr(), pos: t.pos });
      } else {
        args.push(this.expr());
      }
    } while (this.accept(","));
    this.expect(")");
    return args;
  }

  private primary(): Ast {
    const t = this.next();
    switch (t.kind) {
      case "int": return { k: "int", v: t.value as number, pos: t.pos };
      case "double": return { k: "double", v: t.value as number, pos: t.pos };
      case "string": return { k: "string", v: t.value as string, pos: t.pos };
      case "ident": return { k: "name", name: t.text, pos: t.pos };
      case "keyword":
        if (t.text === "true" || t.text === "false") return { k: "bool", v: t.text === "true", pos: t.pos };
        break;
      case "op":
        if (t.text === "(") {
          const e = this.expr();
          this.expect(")");
          return e;
        }
        if (t.text === "[") {
          const items: Ast[] = [];
          if (!this.accept("]")) {
            do items.push(this.expr()); while (this.accept(","));
            this.expect("]");
          }
          return { k: "list", items, pos: t.pos };
        }
        break;
    }
    throw new JetError(t.kind === "eof" ? "unexpected end of expression" : `unexpected '${t.text}'`, t.pos);
  }
}
