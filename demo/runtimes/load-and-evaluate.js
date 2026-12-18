import { readFileSync } from "node:fs";
import { Program } from "@jet-lang/runtime";

// Load once: parses and type-checks the rule. Takes JSON text or an object.
const rules = new Program(readFileSync("shipping.jet.json", "utf8"));   // throws JetError: see Handle errors

// Evaluate as often as you like. Each call throws JetRuntimeError on bad inputs.
const basket = [{ price: 120.5, qty: 2 }, { price: 30, qty: 1 }];

const sweden = rules.evaluate({ orders: basket, country: "SE" });
console.log(JSON.stringify(sweden));   // {"fee":39,"total":271}

const member = rules.evaluate({ orders: basket, country: "US", is_member: true });
console.log(JSON.stringify(member));   // {"fee":0,"total":271}
