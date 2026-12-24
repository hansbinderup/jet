// A tiny app that uses the package, run by CI to check it installs and works.
import Jet

let rules = try JetProgram("""
    {
      "jet": "\(JetProgram.version)",
      "inputs": { "total": "double", "is_member": "bool = false" },
      "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
      "outputs": ["fee"]
    }
    """)
let outputs = try rules.evaluate(["total": 120])
precondition(outputs == ["fee": 39], "unexpected \(outputs)")

let problems = JetProgram.validate(#"{"jet": "\#(JetProgram.version)", "steps": {"a": "b + 1"}, "outputs": ["a"]}"#)
precondition(problems.map(\.code) == ["unknown_name"], "expected unknown_name, got \(problems)")

do {
    _ = try JetProgram("{")
    preconditionFailure("expected a JetError")
} catch is JetError {}

print("Jet (Swift) package OK \(outputs)")
