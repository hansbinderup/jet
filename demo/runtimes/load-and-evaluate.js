import { readFileSync } from "node:fs";
import { Program, JetError, JetRuntimeError } from "@jet-lang/runtime";

// Load once: parses and type-checks the rule. Takes JSON text or an object.
// A broken rule throws a JetError here.
let rules;
try {
  rules = new Program(readFileSync("shipping.jet.json", "utf8"));
} catch (e) {
  if (!(e instanceof JetError)) throw e;
  console.error(`rule rejected: ${e.message}`);
  process.exit(1);
}

// Evaluate as often as you like. Bad inputs throw a JetRuntimeError.
function shipping(inputs) {
  try {
    return rules.evaluate(inputs);
  } catch (e) {
    if (!(e instanceof JetRuntimeError)) throw e;
    console.error(`evaluation failed: ${e.message}`);
    return null;
  }
}

const basket = [{ price: 120.5, qty: 2 }, { price: 30, qty: 1 }];
console.log(JSON.stringify(shipping({ orders: basket, country: "SE" })));                    // {"fee":39,"total":271}
console.log(JSON.stringify(shipping({ orders: basket, country: "US", is_member: true })));   // {"fee":0,"total":271}
