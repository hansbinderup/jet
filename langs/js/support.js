// Shared helpers for the JavaScript runtime. Spliced into jet.js by the generator.

/** Evaluation failed (invalid input, division by zero, index out of range, ...). */
export class JetRuntimeError extends Error {
  constructor(message) {
    super(message);
    this.name = "JetRuntimeError";
  }
}

const fail = (msg) => { throw new JetRuntimeError(msg); };
// jet:ide-only:begin
export { fail };
// jet:ide-only:end
