import Foundation
import Jet

// Load once: parses and type-checks the rule. In an app, read the text from the bundle or a download.
let text = try String(contentsOfFile: "shipping.jet.json", encoding: .utf8)
let rules = try JetProgram(text)  // throws JetError: see Handle errors

// Evaluate as often as you like. Each call throws JetRuntimeError on bad inputs.
let basket: JetValue = [["price": 120.5, "qty": 2], ["price": 30, "qty": 1]]

let sweden = try rules.evaluate(["orders": basket, "country": "SE"])
print(sweden.json)  // {"fee":39,"total":271.0}

let member = try rules.evaluate(["orders": basket, "country": "US", "is_member": true])
print(member.json)  // {"fee":0,"total":271.0}
