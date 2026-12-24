import Foundation
import Jet

// A broken rule fails when it loads, so it can be rejected on upload.
do {
    _ = try JetProgram(String(contentsOfFile: "typo.jet.json", encoding: .utf8))
} catch let e as JetError {
    print("rejected: \(e.message)")  // rejected: steps.fee, column 4: unknown name 'totl'
}

// A valid rule can still fail on bad input while it runs.
let split = try JetProgram(String(contentsOfFile: "split.jet.json", encoding: .utf8))
for people: JetValue in [4, 0] {
    do {
        print(try split.evaluate(["bill": 100, "people": people]).json)  // {"share":25}
    } catch let e as JetRuntimeError {
        print("failed: \(e.message)")  // failed: division by zero
    }
}
