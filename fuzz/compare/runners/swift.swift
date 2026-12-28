// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the Swift runtime.
import Foundation

struct Boom: Error, CustomStringConvertible {
    let description = "boom"
}

let functions: [String: JetFunction] = [
    "limit": JetFunction("double, double, double -> double") { a in
        let x = a[0].doubleValue!, lo = a[1].doubleValue!, hi = a[2].doubleValue!
        return .double(x < lo ? lo : x > hi ? hi : x)
    },
    "count_keys": JetFunction("json -> int") { a in .int(Int64(a[0].objectValue?.count ?? a[0].listValue?.count ?? 0)) },
    "echo": JetFunction("json -> json") { a in a[0] },
    "bad_result": JetFunction("int -> int") { _ in "oops" },
    "boom": JetFunction("int -> int") { _ in throw Boom() },
]

func show(_ p: JetProblem) -> JetValue {
    var members: [(String, JetValue)] = [("code", .string(p.code)), ("message", .string(p.message)), ("path", .string(p.path))]
    if let line = p.line, let column = p.column { members += [("line", .int(Int64(line))), ("column", .int(Int64(column)))] }
    if let hint = p.hint { members.append(("hint", .string(hint))) }
    return .object(JetObject(members))
}

func run(_ program: String, _ inputs: String, _ maxWork: Int) -> JetValue {
    do {
        let problems = JetProgram.validate(program, functions: functions)
        if !problems.isEmpty { return ["problems": .list(problems.map(show))] }
        return ["outputs": .object(try JetProgram(program, functions: functions, maxWork: maxWork).evaluate(json: inputs))]
    } catch let e as JetRuntimeError {
        return ["error": .string(e.message)]
    } catch {
        return ["crash": .string("\(error)")]
    }
}

@main
struct Compare {
    static func main() {
        while let line = readLine() {
            let parts = line.utf8.split(separator: 9, omittingEmptySubsequences: false).map { String($0)! }
            FileHandle.standardOutput.write(Data((run(parts[0], parts[1], Int(parts[2])!).json + "\n").utf8))
        }
    }
}
