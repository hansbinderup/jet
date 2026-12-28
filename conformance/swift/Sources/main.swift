// Runs the conformance suite against the generated Swift runtime, from the repository root.
//
//     swift run --package-path conformance/swift run-swift [filter] [--write-bytecode DIR] [--target PRESET] [--root DIR]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset. --root DIR is the repository, for
// running it from elsewhere, such as in a simulator.
// --threads N [--seconds S] runs the cases from N threads at once: see "Threads" in conformance/README.md.
import Foundation
import Jet

let fetchURL = "https://api.example/items"
let fetchResponse: JetValue = [
    "data": [
        "items": [["name": "apple", "price": 10.5, "tags": ["fruit"]], ["name": "bread", "price": 2, "tags": []]],
        "count": 2,
        "next": .null,
    ],
]

struct TestError: Error {}

// Test host functions; see conformance/README.md.
let testFunctions: [String: JetFunction] = [
    "matches": JetFunction("string, string -> bool") { a in
        .bool(try Regex(a[1].stringValue!).firstMatch(in: a[0].stringValue!) != nil)
    },
    "limit": JetFunction("double, double, double -> double") { a in
        .double(min(max(a[0].doubleValue!, a[1].doubleValue!), a[2].doubleValue!))
    },
    "total_qty": JetFunction("list<Item> -> int") { a in .int(a[0].listValue!.reduce(0) { $0 + $1["qty"]!.intValue! }) },
    "point": JetFunction("int, int -> Point") { a in ["x": a[0], "y": a[1]] },
    "bad_result": JetFunction("int -> int") { _ in "oops" },
    "boom": JetFunction("int -> int") { _ in throw TestError() },
    "fetch": JetFunction("string -> json") { a in a[0].stringValue == fetchURL ? fetchResponse : ["error": "not found"] },
    "count_keys": JetFunction("json -> int") { a in
        guard let n = a[0].objectValue?.count ?? a[0].listValue?.count else { throw TestError() }
        return .int(Int64(n))
    },
]

/// Deep equality where numbers compare by value (3 == 3.0).
func same(_ a: JetValue?, _ b: JetValue?) -> Bool {
    switch (a, b) {
    case (.list(let x)?, .list(let y)?): return x.count == y.count && zip(x, y).allSatisfy { same($0, $1) }
    case (.object(let x)?, .object(let y)?): return x.count == y.count && x.allSatisfy { same($0.value, y[$0.key]) }
    case (.int?, .double?), (.double?, .int?): return a!.doubleValue == b!.doubleValue
    default: return a == b
    }
}

/// validate() must agree with loading: no problems for a good program, the listed ones otherwise.
func checkProblems(_ suite: JetObject, _ problems: [JetProblem]) -> String? {
    if let want = suite["problems"]?.listValue {
        if problems.count != want.count { return "expected \(want.count) problems, got \(problems)" }
        for (i, (w, got)) in zip(want, problems).enumerated() {
            let given: [(String, JetValue?)] = [
                ("code", .string(got.code)), ("path", .string(got.path)), ("line", got.line.map { .int(Int64($0)) }),
                ("column", got.column.map { .int(Int64($0)) }), ("hint", got.hint.map { .string($0) }),
            ]
            for (key, v) in given where w[key] != v { return "problem \(i): expected \(key) \(w[key] ?? "none"), got \(got)" }
            if let text = w["message"]?.stringValue, !got.message.contains(text) {
                return "problem \(i): expected message containing '\(text)', got \(got)"
            }
        }
        return nil
    }
    if let text = suite["compile_error"]?.stringValue {
        return problems.contains { "\($0.path): \($0.message)".contains(text) } ? nil : "expected a problem containing '\(text)', got \(problems)"
    }
    return problems.isEmpty ? nil : "expected no problems, got \(problems)"
}

/// A JetError must carry the same problems as validate(), and be the first of them.
func checkError(_ e: JetError, _ problems: [JetProblem]) -> String? {
    guard let want = problems.first else { return "JetError: \(e.message)" }
    if e.problems != problems { return "expected the problems \(problems), got \(e.problems)" }
    return e.code == want.code && e.message.hasSuffix(want.message) ? nil : "expected the first problem, \(want), got \(e.message)"
}

/// The names a program gives must be the ones it declares, in order.
func checkNames(_ program: JetProgram, _ rules: JetObject) -> String? {
    let inputs = (rules["inputs"]?.objectValue ?? [:]).map(\.key), outputs = rules["outputs"]!.listValue!.map { $0.stringValue! }
    if program.inputNames == inputs && program.outputNames == outputs { return nil }
    return "expected the names \(inputs) and \(outputs), got \(program.inputNames) and \(program.outputNames)"
}

/// Every host function a suite's program calls.
func suiteFunctions(_ suite: JetObject) -> [String: JetFunction] {
    let names = (suite["functions"]?.listValue ?? []).map { $0.stringValue! }
    var functions = Dictionary(uniqueKeysWithValues: names.map { ($0, testFunctions[$0]!) })
    for (name, f) in suite["fixed_functions"]?.objectValue ?? [:] {
        let returns = f["returns"]!
        functions[name] = JetFunction(f["sig"]!.stringValue!) { _ in returns }
    }
    return functions
}

/// Runs one case with its inputs as JSON text and as values ("inputs_text" has only the text); gives what is wrong with each, or nil.
func runCase(_ program: JetProgram, _ c: JetValue) -> [(how: String, problem: String?)] {
    let inputs = c["inputs"]?.objectValue, text = c["inputs_text"]?.stringValue ?? inputs!.json
    let wantError = c["error"] == true
    var runs = [("text", { try program.evaluate(json: text) })]
    if let inputs { runs.append(("values", { try program.evaluate(inputs) })) }
    return runs.map { how, run in
        do {
            let out = try run()
            if wantError { return (how, "expected an error, got \(out)") }
            return (how, same(.object(out), c["outputs"]) ? nil : "expected \(c["outputs"]!), got \(out)")
        } catch let e as JetRuntimeError {
            return (how, wantError ? nil : "threw JetRuntimeError: \(e.message)")
        } catch {  // any other error is a runtime bug
            return (how, "threw \(type(of: error)): \(error)")
        }
    }
}

/// --threads: every thread loads every program and runs every case, on programs that all threads share.
/// A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
final class ThreadRunner: @unchecked Sendable {
    struct Suite {
        let file: String
        let suite: JetObject
        let functions: [String: JetFunction]
        let source: String
        let cases: [JetValue]
    }

    private let suites: [Suite]
    private let seconds: Double
    private let lock = NSLock()  // for everything below
    private var programs: [String: JetProgram] = [:]
    private var failures: [String] = []
    private var loads = 0, evaluations = 0, stop = false

    init(_ files: [(String, JetObject)], seconds: Double) {
        suites = files.map { file, suite in
            Suite(file: file, suite: suite, functions: suiteFunctions(suite), source: suite["source"]?.stringValue ?? suite["program"]!.json,
                  cases: suite["cases"]?.listValue ?? [])
        }
        self.seconds = seconds
    }

    private func locked<T>(_ body: () -> T) -> T {
        lock.lock()
        defer { lock.unlock() }
        return body()
    }

    private func check(_ file: String, _ problem: String?) {
        guard let problem else { return }
        locked {
            failures.append("\(file): \(problem)")
            if failures.count >= 20 { stop = true }
        }
    }

    private func load(_ s: Suite) {
        let problems = JetProgram.validate(s.source, functions: s.functions)
        check(s.file, checkProblems(s.suite, problems))
        do {
            let program = try JetProgram(s.source, functions: s.functions)
            let old = locked { () -> JetProgram? in
                defer { programs[s.file] = program }
                return programs[s.file]
            }
            _ = old  // freed outside the lock, unless another thread still evaluates it
        } catch let e as JetError { check(s.file, checkError(e, problems)) } catch { check(s.file, "threw \(error)") }
        do { _ = try JetBytecode.compile(s.source, functions: s.functions) } catch let e as JetError {
            if problems.isEmpty && e.code != "unsupported" { check(s.file, "compile: \(e)") }
        } catch { check(s.file, "threw \(error)") }
        locked { loads += 1 }
    }

    private func evaluate(_ s: Suite) {
        guard let program = locked({ programs[s.file] }) else { return }
        var count = 0
        for c in s.cases {
            for (_, problem) in runCase(program, c) {
                check(s.file, problem)
                count += 1
            }
        }
        locked { evaluations += count }
    }

    private func work(_ i: Int) {
        // Together and in the same order, so that the first use of everything happens on many threads.
        for s in suites where !locked({ stop }) {
            load(s)
            evaluate(s)
        }
        let end = Date().addingTimeInterval(seconds)
        var n = i
        while !locked({ stop }) && Date() < end {
            let s = suites[n % suites.count]
            if n % 50 == 0 { load(s) }
            evaluate(s)
            n += 1
        }
    }

    func run(threads: Int) -> Bool {
        let start = DispatchGroup(), done = DispatchGroup()
        start.enter()
        for i in 0..<threads {
            done.enter()
            let thread = Thread {
                start.wait()
                self.work(i)
                done.leave()
            }
            thread.stackSize = 8 * 1024 * 1024  // a sanitizer makes every frame bigger
            thread.start()
        }
        start.leave()
        done.wait()
        for f in failures { print("FAIL \(f)") }
        print("swift: \(threads) threads, \(loads) loads, \(evaluations) evaluations, \(failures.count) failed")
        return failures.isEmpty
    }
}

struct Runner {
    var filter: String?
    var threads: Int?
    var seconds = 10.0
    var bytecodeDir: URL?
    var target = JetTarget.full
    var passed = 0
    var failures: [String] = []
    var compiled = 0
    var notCompiled = 0

    init() throws {
        var args = Array(CommandLine.arguments.dropFirst())
        func flag(_ name: String) -> String? {
            guard let i = args.firstIndex(of: name), i + 1 < args.count else { return nil }
            defer { args.removeSubrange(i...i + 1) }
            return args[i + 1]
        }
        if let root = flag("--root"), !FileManager.default.changeCurrentDirectoryPath(root) { fatalError("--root: no folder \(root)") }
        if let dir = flag("--write-bytecode") {
            bytecodeDir = URL(fileURLWithPath: dir)
            try FileManager.default.createDirectory(at: bytecodeDir!, withIntermediateDirectories: true)
        }
        threads = flag("--threads").map { Int($0)! }
        if let s = flag("--seconds") { seconds = Double(s)! }
        let preset = flag("--target") ?? "full"
        guard let target = ["full": JetTarget.full, "numeric": .numeric, "minimal": .minimal][preset] else {
            fatalError("--target: expected full, numeric or minimal, got \(preset)")
        }
        self.target = target
        filter = args.first
    }

    mutating func check(_ name: String, _ problem: String?) {
        if let problem { failures.append("\(name): \(problem)") } else { passed += 1 }
    }

    func suites() throws -> [(String, JetObject)] {
        let cases = URL(fileURLWithPath: "conformance/cases")
        return try FileManager.default.contentsOfDirectory(atPath: cases.path).sorted()
            .filter { file in file.hasSuffix(".json") && filter.map(file.contains) != false }
            .map { ($0, try JetValue(json: String(contentsOf: cases.appendingPathComponent($0), encoding: .utf8)).objectValue!) }
    }

    mutating func run() throws {
        for (file, suite) in try suites() { try runSuite(file, suite) }
        checkValues()
    }

    /// Loads a suite's program and runs its cases.
    mutating func runSuite(_ file: String, _ suite: JetObject) throws {
        let functions = suiteFunctions(suite)
        // "source": raw text, for invalid JSON
        let source = suite["source"]?.stringValue ?? suite["program"]!.json
        for f in suite["bad_functions"]?.listValue ?? [] {
            let name = f["name"]!.stringValue!, want = "function '\(name)': \(f["error"]!.stringValue!)"
            do {
                _ = try JetProgram(source, functions: [name: JetFunction(f["sig"]!.stringValue!) { _ in .null }])
                check("\(file): \(want)", "loaded")
            } catch let e as JetError {
                check("\(file): \(want)", e.code == "invalid_function" && "\(e)".contains(want) ? nil : "got \(e.code), \(e)")
            }
        }
        let problems = JetProgram.validate(source, functions: functions)
        if let wrong = checkProblems(suite, problems) { return check("\(file): validate", wrong) }
        if let parsed = suite["program"]?.objectValue, let wrong = checkProblems(suite, JetProgram.validate(parsed, functions: functions)) {
            return check("\(file): validate parsed", wrong)
        }

        let program: JetProgram
        do {
            program = try JetProgram(source, functions: functions)
        } catch let e as JetError {
            return check("\(file): load", checkError(e, problems))
        }
        if let problem = problems.first { return check(file, "expected a load error, \(problem.message)") }
        check("\(file): names", checkNames(program, suite["program"]!.objectValue!))
        if suite["program"]!["jet"]?.stringValue != JetProgram.version { check(file, "version is \(JetProgram.version)") }
        if let bytecodeDir { try writeBytecode(bytecodeDir, file, source, functions) }
        // A program that is already parsed loads the same.
        if let parsed = suite["program"]?.objectValue { _ = try JetProgram(parsed, functions: functions) }

        for c in suite["cases"]!.listValue! {
            for (how, problem) in runCase(program, c) {
                let problem = try problem ?? (how == "values" ? checkWork(c, source, functions) : nil)
                check("\(file) [\(c["name"] ?? "?")] (\(how))", problem)
            }
        }
    }

    /// "work" in a case: evaluating passes with that as its limit, and not with one less.
    func checkWork(_ c: JetValue, _ source: String, _ functions: [String: JetFunction]) throws -> String? {
        guard let work = c["work"]?.intValue.map({ Int($0) }) else { return nil }
        func error(_ limit: Int) throws -> String? {
            let program = try JetProgram(source, functions: functions, maxWork: limit)
            do {
                _ = try program.evaluate(c["inputs"]!.objectValue!)
                return nil
            } catch let e as JetRuntimeError {
                return e.message
            }
        }
        if let at = try error(work) { return "with \(work) as its limit: \(at)" }
        if work == 0 { return nil }
        let below = try error(work - 1) ?? "passes too"
        return below.contains("more work than its limit of \(work - 1)") ? nil : "with \(work - 1) as its limit: \(below)"
    }

    mutating func writeBytecode(_ dir: URL, _ file: String, _ source: String, _ functions: [String: JetFunction]) throws {
        do {
            let bytes = try JetBytecode.compile(source, functions: functions, target: target)
            try Data(bytes).write(to: dir.appendingPathComponent(file.replacingOccurrences(of: ".json", with: ".jetb")))
            compiled += 1
        } catch let e as JetError {
            if e.code == "unsupported" { notCompiled += 1 } else { check("\(file): compile", "\(e.code): \(e.message)") }
        }
    }

    /// What is particular to Swift, so not in the shared cases.
    mutating func checkValues() {
        func expect(_ name: String, _ ok: @autoclosure () throws -> Bool) {
            do { check("swift: \(name)", try ok() ? nil : "failed") } catch { check("swift: \(name)", "threw \(error)") }
        }
        func eval(_ expr: String, _ inputs: JetObject = [:]) throws -> JetValue? {
            let types = JetObject(inputs.map { ($0.key, "string") })
            return try JetProgram(["jet": "0.1", "inputs": .object(types), "steps": ["r": .string(expr)], "outputs": ["r"]]).evaluate(inputs)["r"]
        }

        // Swift says these two are equal; Jet compares code points.
        let one = "\u{E9}", two = "e\u{301}"
        expect("strings compare by code point", try eval("a == b", ["a": .string(one), "b": .string(two)]) == false)
        expect("in compares by code point", try eval("a in [b]", ["a": .string(one), "b": .string(two)]) == false)
        expect("distinct compares by code point", try eval("[a, b].distinct().size()", ["a": .string(one), "b": .string(two)]) == 2)
        expect("contains finds code points, not characters", try eval("a.contains('e')", ["a": .string(two)]) == true)
        expect("a CRLF is two characters", try eval("a.length()", ["a": "\r\n"]) == 2)
        expect("keys compare by code point", try JetValue(json: "{\"\(one)\": 1, \"\(two)\": 2}").objectValue?.count == 2)

        // JetObject is an ordered dictionary.
        var o: JetObject = ["b": 1, "a": 2, "b": 3]
        expect("a repeated key keeps the last value", o.json == #"{"b":3,"a":2}"#)
        o["c"] = nil
        o["b"] = nil
        o["c"] = .null
        expect("setting nil removes, .null stores", o.json == #"{"a":2,"c":null}"#)
        expect("equality ignores order", o == ["c": .null, "a": 2] && o.hashValue == (["c": .null, "a": 2] as JetObject).hashValue)
        let many = JetObject((0..<100).map { ("k\($0)", .int($0)) })
        expect("many keys", many["k57"] == 57 && many["k100"] == nil && many.count == 100)
        expect("from and to a dictionary", JetObject(["b": 1, "a": 2] as [String: JetValue]).json == #"{"a":2,"b":1}"# && o.dictionary.count == 2)

        // JSON text and Codable.
        let text = #"{"a":[1,2.5,"x\n\u0001",null,true],"b":{"c":-9223372036854775808,"d":1e+300}}"#
        expect("JSON text round trip", try JetValue(json: text).json == text)
        expect("Codable round trip", try JSONDecoder().decode(JetValue.self, from: JSONEncoder().encode(JetValue(json: text))) == JetValue(json: text))
        expect("a host error is the cause", try {
            let p = try JetProgram(#"{"jet": "0.1", "steps": {"r": "boom(1)"}, "outputs": ["r"]}"#, functions: testFunctions.filter { $0.key == "boom" })
            do { _ = try p.evaluate() } catch let e as JetRuntimeError { return e.cause is TestError }
            return false
        }())
        expect("a bad function is a load error", JetProgram.validate("{}", functions: [:]).first?.code == "invalid_program"
            && JetProgram.validate(#"{"jet": "0.1", "steps": {}, "outputs": []}"#, functions: ["map": testFunctions["boom"]!]).first?.code == "invalid_function")

        // Neither deep nor long input may exhaust the stack.
        let deep = String(repeating: "[", count: 512) + String(repeating: "]", count: 512)
        expect("JSON 512 levels deep", try JetValue(json: deep).json == deep)
        expect("JSON 513 levels deep is refused", (try? JetValue(json: "[\(deep)]")) == nil)
        // Each kind of nesting, repeated until the program no longer loads: the last one that does must evaluate.
        for wrap in ["(#)", "[#][0]", "!#", "true && #", "if true then # else b", "true ? # : b", "b.is(#)", "[1].any(x# => #)", "[b].map(y# => #)[0]", "(j.k ?? #)"] {
            let functions = ["is": JetFunction("bool, bool -> bool") { a in a[1] }]
            var program: JetProgram?
            var expr = "b"
            for level in 0... {
                let inner = expr
                expr = wrap.replacingOccurrences(of: "x#", with: "x\(level)").replacingOccurrences(of: "y#", with: "y\(level)")
                    .replacingOccurrences(of: "#", with: inner)
                let next = try? JetProgram(["jet": "0.1", "inputs": ["b": "bool", "j": "json"], "steps": ["r": .string(expr)], "outputs": ["r"]], functions: functions)
                if next == nil { break }
                program = next
            }
            expect("\(wrap) as deep as it goes", try program!.evaluate(["b": true, "j": .object([:])])["r"]?.boolValue != nil)
        }
        let chain = JetObject((0..<20_000).map { ("s\($0)", $0 == 19_999 ? "1" : "s\($0 + 1) + 1") })
        expect("a chain of 20000 steps", try JetProgram(["jet": "0.1", "steps": .object(chain), "outputs": ["s0"]]).evaluate()["s0"] == 20_000)
    }
}

// In a thread with a 512 KB stack, which is what an iOS app's background threads have: the deepest rules
// and data that Jet allows must fit in it.
let thread = Thread {
    do {
        var runner = try Runner()
        // work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
        if let threads = runner.threads { exit(ThreadRunner(try runner.suites().filter { !$0.0.hasPrefix("work-limit-") }, seconds: runner.seconds).run(threads: threads) ? 0 : 1) }
        try runner.run()
        for f in runner.failures { print("FAIL \(f)") }
        print("swift: \(runner.passed) passed, \(runner.failures.count) failed")
        if let dir = runner.bytecodeDir {
            print("bytecode: \(runner.compiled) programs compiled to \(dir.relativePath), \(runner.notCompiled) not supported by micro-jet")
        }
        exit(runner.failures.isEmpty ? 0 : 1)
    } catch {
        print("error: \(error)")
        exit(1)
    }
}
thread.stackSize = 512 * 1024
thread.start()
while true { sleep(1000) }
