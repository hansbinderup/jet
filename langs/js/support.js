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

// ------------------------------------------------------------------ work
// What the running evaluation may still do (SPEC.md, "Work"). JavaScript runs one evaluation at a time;
// one that a host function starts has its own, see Program.evaluate.
let workLeft = 0, workLimit = 0;

function spend(n) {
  workLeft -= n;
  if (workLeft < 0) fail(Msg.too_much_work(workLimit));
}

/** What a text counts: 1 per WORK_TEXT whole characters. */
function textWork(s) {
  if (s.length < WORK_TEXT) return 0;
  let n = s.length;
  for (let i = 1; i < s.length; i++) {
    if ((s.charCodeAt(i) & 0xfc00) === 0xdc00 && (s.charCodeAt(i - 1) & 0xfc00) === 0xd800) n--;  // one character in two units
  }
  return Math.floor(n / WORK_TEXT);
}

// Each counts an operator's argument and returns it.
function text(s) {
  if (s.length >= WORK_TEXT) spend(textWork(s));
  return s;
}
function items(xs) {
  spend(xs.length);
  return xs;
}
function texts(xs) {
  spend(xs.length);
  for (const s of xs) text(s);
  return xs;
}

/** Counts a json value that leaves the rule. It has its own stack, as json can nest without end. */
function jsonWork(v) {
  const open = [v];
  while (open.length) {
    const j = open.pop();
    if (typeof j === "string") text(j);
    else if (typeof j === "object" && j !== null) {
      const parts = Array.isArray(j) ? items(j) : (texts(Object.keys(j)), Object.values(j));
      for (const x of parts) if (typeof x === "string" || typeof x === "object") open.push(x);
    }
  }
}
// jet:ide-only:begin
export { fail, failMissing, JetMissing, spend, text, texts, textWork };
// jet:ide-only:end
