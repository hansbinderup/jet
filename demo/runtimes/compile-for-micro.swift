import Foundation
import Jet

// Compile on the server or in the app; devices load the file with microjet_load_bytecode.
let rules = try String(contentsOfFile: "shipping.jet.json", encoding: .utf8)
let bytes = try JetBytecode.compile(rules)
try Data(bytes).write(to: URL(fileURLWithPath: "shipping.jetb"))
print("shipping.jetb: \(bytes.count) bytes")  // shipping.jetb: 372 bytes

// Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
do {
    _ = try JetBytecode.compile(rules, target: .numeric)
} catch let e as JetError {
    print("\(e.code): \(e.message)")  // unsupported: the target has no strings ...
}
