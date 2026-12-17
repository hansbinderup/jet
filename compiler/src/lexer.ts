import { JetError } from "./errors.ts";

export type TokenKind =
  | "int" | "double" | "string" | "ident" | "keyword" | "op" | "eof";

export interface Token {
  kind: TokenKind;
  text: string;
  /** Decoded value for literals. */
  value?: string | number;
  pos: number;
}

export const KEYWORDS = new Set(["if", "then", "else", "true", "false", "in"]);

// Longest operators first so "<=" wins over "<".
const OPERATORS = [
  "=>", "==", "!=", "<=", ">=", "&&", "||",
  "+", "-", "*", "/", "%", "<", ">", "!", "?", ":", ".", ",", "(", ")", "[", "]",
];

export function tokenize(src: string): Token[] {
  const tokens: Token[] = [];
  let i = 0;
  while (i < src.length) {
    const c = src[i];
    if (/\s/.test(c)) { i++; continue; }
    const start = i;

    if (/[0-9]/.test(c)) {
      while (i < src.length && /[0-9]/.test(src[i])) i++;
      let isDouble = false;
      if (src[i] === "." && /[0-9]/.test(src[i + 1] ?? "")) {
        isDouble = true;
        i++;
        while (i < src.length && /[0-9]/.test(src[i])) i++;
      }
      if (src[i] === "e" || src[i] === "E") {
        let j = i + 1;
        if (src[j] === "+" || src[j] === "-") j++;
        if (/[0-9]/.test(src[j] ?? "")) {
          isDouble = true;
          i = j;
          while (i < src.length && /[0-9]/.test(src[i])) i++;
        }
      }
      const text = src.slice(start, i);
      if (/[A-Za-z_]/.test(src[i] ?? "")) {
        throw new JetError(`invalid number '${text}${src[i]}'`, start);
      }
      if (isDouble) {
        if (!Number.isFinite(Number(text))) throw new JetError(`double literal out of range: ${text}`, start);
        tokens.push({ kind: "double", text, value: Number(text), pos: start });
      } else {
        const v = Number(text);
        if (!Number.isSafeInteger(v)) throw new JetError(`integer literal out of range: ${text}`, start);
        tokens.push({ kind: "int", text, value: v, pos: start });
      }
      continue;
    }

    if (/[A-Za-z_]/.test(c)) {
      while (i < src.length && /[A-Za-z0-9_]/.test(src[i])) i++;
      const text = src.slice(start, i);
      tokens.push({ kind: KEYWORDS.has(text) ? "keyword" : "ident", text, pos: start });
      continue;
    }

    if (c === "'" || c === '"') {
      i++;
      let out = "";
      for (;;) {
        if (i >= src.length) throw new JetError("unterminated string", start);
        const ch = src[i];
        if (ch === c) { i++; break; }
        if (ch === "\\") {
          const e = src[i + 1];
          i += 2;
          switch (e) {
            case "\\": out += "\\"; break;
            case "'": out += "'"; break;
            case '"': out += '"'; break;
            case "n": out += "\n"; break;
            case "t": out += "\t"; break;
            case "r": out += "\r"; break;
            case "u": {
              const m = /^\{([0-9A-Fa-f]{1,6})\}/.exec(src.slice(i));
              if (!m) throw new JetError("invalid \\u escape, expected \\u{XXXX}", i - 2);
              const cp = parseInt(m[1], 16);
              if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
                throw new JetError("invalid code point in \\u escape", i - 2);
              }
              out += String.fromCodePoint(cp);
              i += m[0].length;
              break;
            }
            default:
              throw new JetError(`invalid escape '\\${e ?? ""}'`, i - 2);
          }
          continue;
        }
        out += ch;
        i++;
      }
      tokens.push({ kind: "string", text: src.slice(start, i), value: out, pos: start });
      continue;
    }

    const op = OPERATORS.find((o) => src.startsWith(o, i));
    if (op) {
      tokens.push({ kind: "op", text: op, pos: start });
      i += op.length;
      continue;
    }
    throw new JetError(`unexpected character '${c}'`, start);
  }
  tokens.push({ kind: "eof", text: "end of expression", pos: src.length });
  return tokens;
}
