/** An error in a Jet program. `pos` is a 0-based column in the expression, if known. */
export class JetError extends Error {
  pos?: number;
  where?: string;

  constructor(message: string, pos?: number) {
    super(message);
    this.name = "JetError";
    this.pos = pos;
  }

  /** Attach the location (e.g. `steps.total`) and rewrite the message to include it. */
  at(where: string): JetError {
    if (this.where === undefined) {
      this.where = where;
      const col = this.pos !== undefined ? `, column ${this.pos + 1}` : "";
      this.message = `${where}${col}: ${this.message}`;
    }
    return this;
  }
}
