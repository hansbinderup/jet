// Benchmarks the Swift runtime on bench/cases. bench/run.sh compiles this file together with the runtime.
//
// Times "load" (JetProgram from the program text) and "evaluate" (evaluate on parsed inputs) as the
// median of several rounds, each long enough to be steady.
import Foundation

/// Nanoseconds that n calls take.
func time(_ n: Int, _ f: () throws -> Void) rethrows -> Double {
    let start = DispatchTime.now().uptimeNanoseconds
    for _ in 0..<n { try f() }
    return Double(DispatchTime.now().uptimeNanoseconds - start)
}

/// Median nanoseconds per call over 7 rounds of at least 100 ms each.
func timePerCall(_ f: () throws -> Void) rethrows -> Double {
    var n = 1
    while try time(n, f) < 1e8 { n *= 2 }
    return try (0..<7).map { _ in try time(n, f) / Double(n) }.sorted()[3]
}

/// Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".
func scaled(_ c: JetValue) -> JetObject {
    var inputs = c["inputs"]!.objectValue!
    for (key, n) in c["scale"]?.objectValue ?? [:] {
        let src = inputs[key]!.listValue!
        inputs[key] = .list((0..<Int(n.intValue!)).map { i in
            guard var item = src[i % src.count].objectValue, let id = item["id"]?.intValue else { return src[i % src.count] }
            item["id"] = .int(id + Int64(i / src.count * src.count))
            return .object(item)
        })
    }
    return inputs
}

/// Deep equality where numbers compare with a small relative tolerance.
func close(_ a: JetValue?, _ b: JetValue?) -> Bool {
    switch (a, b) {
    case (.object(let x)?, .object(let y)?): return x.count == y.count && x.allSatisfy { close($0.value, y[$0.key]) }
    case (.list(let x)?, .list(let y)?): return x.count == y.count && zip(x, y).allSatisfy { close($0, $1) }
    default:
        guard let x = a?.doubleValue, let y = b?.doubleValue else { return a == b }
        return x == y || abs(x - y) <= 1e-9 * max(abs(x), abs(y))
    }
}

func die(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write(Data((message + "\n").utf8))
    exit(code)
}

var args = Array(CommandLine.arguments.dropFirst())
var jsonOut: String?
if let i = args.firstIndex(of: "--json"), i + 1 < args.count {
    jsonOut = args[i + 1]
    args.removeSubrange(i...i + 1)
}
guard let dir = args.first else { die("usage: bench-swift <cases dir> [--json out.json] [filter]", 2) }

var results: [JetValue] = []
for file in try FileManager.default.contentsOfDirectory(atPath: dir).sorted() where file.hasSuffix(".json") {
    if args.count > 1 && !file.contains(args[1]) { continue }
    let c = try JetValue(json: String(contentsOfFile: "\(dir)/\(file)", encoding: .utf8))
    let name = c["name"]!.stringValue!
    let text = c["program"]!.json
    let inputs = scaled(c)
    let program = try JetProgram(text)
    let got = try program.evaluate(inputs)
    if !close(.object(got), c["outputs"]) { die("\(name): outputs differ from the case file:\n  got  \(got)\n  want \(c["outputs"]!)", 1) }
    let phases: [(String, () throws -> Void)] = [("load", { _ = try JetProgram(text) }), ("evaluate", { _ = try program.evaluate(inputs) })]
    for (phase, f) in phases {
        let ns = try timePerCall(f)
        print("\(name.padding(toLength: 18, withPad: " ", startingAt: 0)) \(phase.padding(toLength: 9, withPad: " ", startingAt: 0))",
              String(format: "%12.1f µs", ns / 1e3))
        results.append(["case": .string(name), "phase": .string(phase), "ns": .double(ns)])
    }
}
if let jsonOut {
    let doc: JetObject = ["runtime": "swift", "results": .list(results)]
    try (doc.json + "\n").write(toFile: jsonOut, atomically: true, encoding: .utf8)
}
