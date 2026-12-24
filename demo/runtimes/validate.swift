import Foundation
import Jet

// validate never throws: it returns every problem, so an editor can mark them all.
let problems = JetProgram.validate(try String(contentsOfFile: "typo.jet.json", encoding: .utf8))

for p in problems {
    print("\(p.path):\(p.line ?? 0):\(p.column ?? 0) \(p.code): \(p.message) (\(p.hint ?? ""))")
}
// steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
// steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
