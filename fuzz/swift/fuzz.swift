// libFuzzer harness for the Swift runtime, built with AddressSanitizer. Checks the contract every
// runtime shares (fuzz/README.md):
//   1. JetProgram.validate never throws or crashes, whatever the bytes.
//   2. JetProgram(...) throws only JetError.
//   3. validate reports no problems exactly when JetProgram(...) succeeds.
//   4. evaluate throws only JetRuntimeError.
// It also compiles every rule that loads to micro-jet bytecode, which throws only JetError.
//
// Swift traps on overflow, a bad index and a failed cast, so those count as crashes too.
// scripts/fuzz.sh compiles this file together with the runtime.

private struct Boom: Error {}

// The same host functions in every harness, so programs that call them load everywhere.
private let functions: [String: JetFunction] = [
    "limit": JetFunction("double, double, double -> double") { a in
        .double(min(max(a[0].doubleValue!, a[1].doubleValue!), a[2].doubleValue!))
    },
    "count_keys": JetFunction("json -> int") { a in .int(Int64(a[0].objectValue?.count ?? a[0].listValue?.count ?? 0)) },
    "bad_result": JetFunction("int -> int") { _ in "oops" },
    "boom": JetFunction("int -> int") { _ in throw Boom() },
]

@_cdecl("LLVMFuzzerTestOneInput")
public func fuzz(_ data: UnsafePointer<UInt8>, _ size: Int) -> CInt {
    let bytes = UnsafeBufferPointer(start: data, count: size)
    let nul = bytes.firstIndex(of: 0)
    let text = String(decoding: bytes[..<(nul ?? size)], as: UTF8.self)
    let inputs = nul.map { String(decoding: bytes[($0 + 1)...], as: UTF8.self) } ?? "{}"

    let problems = JetProgram.validate(text, functions: functions)
    let program: JetProgram
    do {
        // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
        program = try JetProgram(text, functions: functions, maxWork: 100_000)
    } catch let e as JetError {
        if problems.isEmpty { fatalError("loading failed but validate found no problems: \(e)") }
        return 0
    } catch {
        fatalError("loading threw something other than JetError: \(error)")
    }
    if !problems.isEmpty { fatalError("validate found problems but loading succeeded: \(problems[0])") }

    do {
        _ = try JetBytecode.compile(text, functions: functions)
    } catch let e as JetError {
        if e.code != "unsupported" { fatalError("a rule that loads failed to compile: \(e.code): \(e)") }
    } catch {
        fatalError("compile threw something other than JetError: \(error)")
    }
    do {
        _ = try program.evaluate(json: inputs).json
    } catch is JetRuntimeError {
    } catch {
        fatalError("evaluate threw something other than JetRuntimeError: \(error)")
    }
    return 0
}
