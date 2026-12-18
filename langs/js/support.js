// Shared helpers for the JavaScript runtime. Spliced into jet.js by the generator.

/** Evaluation failed (invalid input, division by zero, index out of range, ...). */
export class JetRuntimeError extends Error {
  constructor(message) {
    super(message);
    this.name = "JetRuntimeError";
  }
}

const fail = (msg) => { throw new JetRuntimeError(msg); };

/** Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it. */
class JetMissing extends JetRuntimeError {}
const failMissing = (msg) => { throw new JetMissing(msg); };
// jet:ide-only:begin
export { fail, failMissing, JetMissing };
// jet:ide-only:end
