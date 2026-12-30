import Foundation
import Jet

// The app supplies matches(text, regex). The arguments always have the types in the signature.
let functions = try JetFunctions([
    "matches": ("string, string -> bool", { args in
        .bool(args[0].stringValue!.range(of: args[1].stringValue!, options: .regularExpression) != nil)
    }),
])

// Signatures are checked when the rule loads, before anything runs: a mismatch
// is a load error, like any other mistake in the rule (see Handle errors).
let rules = try JetProgram(String(contentsOfFile: "signup.jet.json", encoding: .utf8), functions: functions)

let ok = try rules.evaluate(["email": " Ada@Example.com ", "username": "ada_l"])
print(ok.json)  // {"valid":true,"email_ok":true,"username_ok":true}

let bad = try rules.evaluate(["email": "ada@example", "username": "Ada L"])
print(bad.json)  // {"valid":false,"email_ok":false,"username_ok":false}
