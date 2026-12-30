// Jet, https://github.com/hansbinderup/jet. Copyright (c) 2026 Hans Binderup. SPDX-License-Identifier: MIT
// GENERATED from spec/jet.spec.json and langs/swift/ by generator/generate.py. Do not edit.
//
// Optional compiler from Jet programs to micro-jet bytecode (SPEC.md, Bytecode), for an app or
// server that sends rules to devices running micro-jet. A file of its own next to Jet.swift: leave
// it out of an app that only evaluates rules.
//
//   let bytes = try JetBytecode.compile(rulesJSON, target: .numeric)

/// The micro-jet build a rule is compiled for: its `MICROJET_*` flags, as its preset sets them or overrides.
/// ``JetBytecode/compile(_:functions:target:)`` refuses a rule that needs a feature the target leaves out, so
/// the device never gets bytecode it would refuse.
public struct JetTarget: Hashable, Sendable {
    /// `MICROJET_DOUBLES`: double values.
    public var doubles: Bool
    /// `MICROJET_STRINGS`: string values.
    public var strings: Bool
    /// `MICROJET_LISTS`: list values.
    public var lists: Bool
    /// `MICROJET_DATES`: the date methods.
    public var dates: Bool
    /// `MICROJET_HOST_FUNCTIONS`: functions the device registers.
    public var hostFunctions: Bool

    public init(doubles: Bool = true, strings: Bool = true, lists: Bool = true, dates: Bool = true, hostFunctions: Bool = true) {
        self.doubles = doubles
        self.strings = strings
        self.lists = lists
        self.dates = dates
        self.hostFunctions = hostFunctions
    }

    /// `MICROJET_PRESET_FULL`: everything.
    public static let full = JetTarget()
    /// `MICROJET_PRESET_NUMERIC`: bool, int, double, records, lists and host functions.
    public static let numeric = JetTarget(strings: false, dates: false)
    /// `MICROJET_PRESET_MINIMAL`: bool, int and records.
    public static let minimal = JetTarget(doubles: false, strings: false, lists: false, dates: false, hostFunctions: false)
}

/// Compiles Jet programs to micro-jet bytecode.
public enum JetBytecode {
    /// Compiles a Jet program to micro-jet bytecode: loads it, then writes its checked steps as instructions for
    /// micro-jet's stack machine. A device running micro-jet loads the result with `microjet_load_bytecode`
    /// without parsing or type checking anything.
    ///
    /// - Parameters:
    ///   - json: the program's JSON text; its hash goes into the bytecode.
    ///   - functions: the functions the devices register, with the same signatures. Never called.
    ///   - target: the device's features, such as `.numeric`.
    /// - Throws: ``JetError`` if the program doesn't load, or with the code `unsupported` if the target can't run
    ///   it: a `json` value, an operator or method micro-jet leaves out, a feature the target leaves out, or a
    ///   rule too large for 16-bit code offsets.
    public static func compile(_ json: String, functions: JetFunctions = JetFunctions(), target: JetTarget = .full) throws -> [UInt8] {
        let program = try JetProgram(json, functions: functions)
        do {
            var writer = try BytecodeWriter(program.loaded, target)
            return try writer.write(sourceHash: sourceHash(json))
        } catch let e as Unsupported {
            throw JetError(problems: [JetProblem(code: "unsupported", message: e.message, path: "")])
        }
    }

    /// FNV-1a 64 of the rule's JSON text, as micro-jet's `microjet_source_hash`.
    private static func sourceHash(_ text: String) -> UInt64 {
        text.utf8.reduce(0xcbf2_9ce4_8422_2325) { ($0 ^ UInt64($1)) &* 0x100_0000_01b3 }
    }
}

/// Why micro-jet can't run a rule, from spec/messages.json.
private enum BytecodeMsg {
    static func unsupported_op(_ name: Any) -> String { "micro-jet does not support '\(name)'" }
    static func unsupported_type(_ name: Any) -> String { "micro-jet does not support the type '\(name)'" }
    static func unsupported_expression() -> String { "micro-jet does not support this expression" }
    static func missing_feature(_ feature: Any, _ flag: Any) -> String { "the target has no \(feature) (MICROJET_\(flag)), which this rule needs" }
    static func missing_host_functions(_ name: Any) -> String { "the target has no host functions (MICROJET_HOST_FUNCTIONS), which this rule needs for '\(name)'" }
    static func code_too_large() -> String { "micro-jet does not support rules this large" }
    static func record_too_large() -> String { "micro-jet does not support records this large" }
    static func tables_too_large() -> String { "this rule is too large for bytecode" }
}

/// micro-jet can't run the rule.
private struct Unsupported: Error {
    let message: String
    init(_ message: String) { self.message = message }
    static let tooLarge = Unsupported(BytecodeMsg.code_too_large())
}

/// One of micro-jet's overloads: its number, signature, whether its result type joins the arguments', and the features it needs.
private struct MicroOp {
    let id: Int
    let signature: String
    let joins: Bool
    let features: Int
}

private let microOps: [Op: MicroOp] = {
    var t: [Op: MicroOp] = [:]
    t[.logical_or] = MicroOp(id: 0, signature: "bool, bool -> bool", joins: false, features: 0)
    t[.logical_and] = MicroOp(id: 1, signature: "bool, bool -> bool", joins: false, features: 0)
    t[.eq_bool] = MicroOp(id: 2, signature: "bool, bool -> bool", joins: false, features: 0)
    t[.eq_int] = MicroOp(id: 3, signature: "int, int -> bool", joins: false, features: 0)
    t[.eq_double] = MicroOp(id: 4, signature: "double, double -> bool", joins: false, features: 1)
    t[.eq_string] = MicroOp(id: 5, signature: "string, string -> bool", joins: false, features: 2)
    t[.ne_bool] = MicroOp(id: 6, signature: "bool, bool -> bool", joins: false, features: 0)
    t[.ne_int] = MicroOp(id: 7, signature: "int, int -> bool", joins: false, features: 0)
    t[.ne_double] = MicroOp(id: 8, signature: "double, double -> bool", joins: false, features: 1)
    t[.ne_string] = MicroOp(id: 9, signature: "string, string -> bool", joins: false, features: 2)
    t[.lt_int] = MicroOp(id: 10, signature: "int, int -> bool", joins: false, features: 0)
    t[.lt_double] = MicroOp(id: 11, signature: "double, double -> bool", joins: false, features: 1)
    t[.lt_string] = MicroOp(id: 12, signature: "string, string -> bool", joins: false, features: 2)
    t[.le_int] = MicroOp(id: 13, signature: "int, int -> bool", joins: false, features: 0)
    t[.le_double] = MicroOp(id: 14, signature: "double, double -> bool", joins: false, features: 1)
    t[.le_string] = MicroOp(id: 15, signature: "string, string -> bool", joins: false, features: 2)
    t[.gt_int] = MicroOp(id: 16, signature: "int, int -> bool", joins: false, features: 0)
    t[.gt_double] = MicroOp(id: 17, signature: "double, double -> bool", joins: false, features: 1)
    t[.gt_string] = MicroOp(id: 18, signature: "string, string -> bool", joins: false, features: 2)
    t[.ge_int] = MicroOp(id: 19, signature: "int, int -> bool", joins: false, features: 0)
    t[.ge_double] = MicroOp(id: 20, signature: "double, double -> bool", joins: false, features: 1)
    t[.ge_string] = MicroOp(id: 21, signature: "string, string -> bool", joins: false, features: 2)
    t[.in_bool] = MicroOp(id: 22, signature: "bool, list<bool> -> bool", joins: false, features: 4)
    t[.in_int] = MicroOp(id: 23, signature: "int, list<int> -> bool", joins: false, features: 4)
    t[.in_double] = MicroOp(id: 24, signature: "double, list<double> -> bool", joins: false, features: 5)
    t[.in_string] = MicroOp(id: 25, signature: "string, list<string> -> bool", joins: false, features: 6)
    t[.add_int] = MicroOp(id: 26, signature: "int, int -> int", joins: false, features: 0)
    t[.add_double] = MicroOp(id: 27, signature: "double, double -> double", joins: false, features: 1)
    t[.concat_string] = MicroOp(id: 28, signature: "string, string -> string", joins: false, features: 2)
    t[.concat_list] = MicroOp(id: 29, signature: "list<T>, list<T> -> list<T>", joins: true, features: 4)
    t[.sub_int] = MicroOp(id: 30, signature: "int, int -> int", joins: false, features: 0)
    t[.sub_double] = MicroOp(id: 31, signature: "double, double -> double", joins: false, features: 1)
    t[.mul_int] = MicroOp(id: 32, signature: "int, int -> int", joins: false, features: 0)
    t[.mul_double] = MicroOp(id: 33, signature: "double, double -> double", joins: false, features: 1)
    t[.div_int] = MicroOp(id: 34, signature: "int, int -> int", joins: false, features: 0)
    t[.div_double] = MicroOp(id: 35, signature: "double, double -> double", joins: false, features: 1)
    t[.mod_int] = MicroOp(id: 36, signature: "int, int -> int", joins: false, features: 0)
    t[.mod_double] = MicroOp(id: 37, signature: "double, double -> double", joins: false, features: 1)
    t[.logical_not] = MicroOp(id: 38, signature: "bool -> bool", joins: false, features: 0)
    t[.neg_int] = MicroOp(id: 39, signature: "int -> int", joins: false, features: 0)
    t[.neg_double] = MicroOp(id: 40, signature: "double -> double", joins: false, features: 1)
    t[.index] = MicroOp(id: 41, signature: "list<T>, int -> T", joins: false, features: 4)
    t[.size] = MicroOp(id: 42, signature: "list<T> -> int", joins: false, features: 4)
    t[.sum_int] = MicroOp(id: 43, signature: "list<int> -> int", joins: false, features: 4)
    t[.sum_double] = MicroOp(id: 44, signature: "list<double> -> double", joins: false, features: 5)
    t[.map] = MicroOp(id: 45, signature: "list<T>, fn<T, U> -> list<U>", joins: false, features: 4)
    t[.filter] = MicroOp(id: 46, signature: "list<T>, fn<T, bool> -> list<T>", joins: false, features: 4)
    t[.all] = MicroOp(id: 47, signature: "list<T>, fn<T, bool> -> bool", joins: false, features: 4)
    t[.any] = MicroOp(id: 48, signature: "list<T>, fn<T, bool> -> bool", joins: false, features: 4)
    t[.count] = MicroOp(id: 49, signature: "list<T>, fn<T, bool> -> int", joins: false, features: 4)
    t[.first] = MicroOp(id: 50, signature: "list<T> -> T", joins: false, features: 4)
    t[.last] = MicroOp(id: 51, signature: "list<T> -> T", joins: false, features: 4)
    t[.reverse] = MicroOp(id: 52, signature: "list<T> -> list<T>", joins: false, features: 4)
    t[.take] = MicroOp(id: 53, signature: "list<T>, int -> list<T>", joins: false, features: 4)
    t[.skip] = MicroOp(id: 54, signature: "list<T>, int -> list<T>", joins: false, features: 4)
    t[.sort_int] = MicroOp(id: 55, signature: "list<int> -> list<int>", joins: false, features: 4)
    t[.sort_double] = MicroOp(id: 56, signature: "list<double> -> list<double>", joins: false, features: 5)
    t[.sort_string] = MicroOp(id: 57, signature: "list<string> -> list<string>", joins: false, features: 6)
    t[.sort_by] = MicroOp(id: 58, signature: "list<T>, fn<T, int|double|string> -> list<T>", joins: false, features: 7)
    t[.distinct_bool] = MicroOp(id: 59, signature: "list<bool> -> list<bool>", joins: false, features: 4)
    t[.distinct_int] = MicroOp(id: 60, signature: "list<int> -> list<int>", joins: false, features: 4)
    t[.distinct_double] = MicroOp(id: 61, signature: "list<double> -> list<double>", joins: false, features: 5)
    t[.distinct_string] = MicroOp(id: 62, signature: "list<string> -> list<string>", joins: false, features: 6)
    t[.avg_int] = MicroOp(id: 63, signature: "list<int> -> double", joins: false, features: 5)
    t[.avg_double] = MicroOp(id: 64, signature: "list<double> -> double", joins: false, features: 5)
    t[.join] = MicroOp(id: 65, signature: "list<string>, string -> string", joins: false, features: 6)
    t[.length] = MicroOp(id: 66, signature: "string -> int", joins: false, features: 2)
    t[.upper] = MicroOp(id: 67, signature: "string -> string", joins: false, features: 2)
    t[.lower] = MicroOp(id: 68, signature: "string -> string", joins: false, features: 2)
    t[.trim] = MicroOp(id: 69, signature: "string -> string", joins: false, features: 2)
    t[.contains] = MicroOp(id: 70, signature: "string, string -> bool", joins: false, features: 2)
    t[.starts_with] = MicroOp(id: 71, signature: "string, string -> bool", joins: false, features: 2)
    t[.ends_with] = MicroOp(id: 72, signature: "string, string -> bool", joins: false, features: 2)
    t[.index_of] = MicroOp(id: 73, signature: "string, string -> int", joins: false, features: 2)
    t[.substring_from] = MicroOp(id: 74, signature: "string, int -> string", joins: false, features: 2)
    t[.substring] = MicroOp(id: 75, signature: "string, int, int -> string", joins: false, features: 2)
    t[.replace] = MicroOp(id: 76, signature: "string, string, string -> string", joins: false, features: 2)
    t[.split] = MicroOp(id: 77, signature: "string, string -> list<string>", joins: false, features: 6)
    t[.time_of_string] = MicroOp(id: 78, signature: "string -> int", joins: false, features: 10)
    t[.date_of_time] = MicroOp(id: 79, signature: "int -> string", joins: false, features: 10)
    t[.datetime_of_time] = MicroOp(id: 80, signature: "int -> string", joins: false, features: 10)
    t[.year] = MicroOp(id: 81, signature: "int -> int", joins: false, features: 8)
    t[.month] = MicroOp(id: 82, signature: "int -> int", joins: false, features: 8)
    t[.day] = MicroOp(id: 83, signature: "int -> int", joins: false, features: 8)
    t[.hour] = MicroOp(id: 84, signature: "int -> int", joins: false, features: 8)
    t[.minute] = MicroOp(id: 85, signature: "int -> int", joins: false, features: 8)
    t[.second] = MicroOp(id: 86, signature: "int -> int", joins: false, features: 8)
    t[.weekday] = MicroOp(id: 87, signature: "int -> int", joins: false, features: 8)
    t[.add_days] = MicroOp(id: 88, signature: "int, int -> int", joins: false, features: 8)
    t[.add_months] = MicroOp(id: 89, signature: "int, int -> int", joins: false, features: 8)
    t[.days_between] = MicroOp(id: 90, signature: "int, int -> int", joins: false, features: 8)
    t[.abs_int] = MicroOp(id: 91, signature: "int -> int", joins: false, features: 0)
    t[.abs_double] = MicroOp(id: 92, signature: "double -> double", joins: false, features: 1)
    t[.min_int] = MicroOp(id: 93, signature: "int, int -> int", joins: false, features: 0)
    t[.min_double] = MicroOp(id: 94, signature: "double, double -> double", joins: false, features: 1)
    t[.min_list_int] = MicroOp(id: 95, signature: "list<int> -> int", joins: false, features: 4)
    t[.min_list_double] = MicroOp(id: 96, signature: "list<double> -> double", joins: false, features: 5)
    t[.max_int] = MicroOp(id: 97, signature: "int, int -> int", joins: false, features: 0)
    t[.max_double] = MicroOp(id: 98, signature: "double, double -> double", joins: false, features: 1)
    t[.max_list_int] = MicroOp(id: 99, signature: "list<int> -> int", joins: false, features: 4)
    t[.max_list_double] = MicroOp(id: 100, signature: "list<double> -> double", joins: false, features: 5)
    t[.clamp_int] = MicroOp(id: 101, signature: "int, int, int -> int", joins: false, features: 0)
    t[.clamp_double] = MicroOp(id: 102, signature: "double, double, double -> double", joins: false, features: 1)
    t[.floor_to_int] = MicroOp(id: 103, signature: "double -> int", joins: false, features: 1)
    t[.ceil_to_int] = MicroOp(id: 104, signature: "double -> int", joins: false, features: 1)
    t[.round_to_int] = MicroOp(id: 105, signature: "double -> int", joins: false, features: 1)
    t[.round_digits] = MicroOp(id: 106, signature: "double, int -> double", joins: false, features: 1)
    t[.pow_int] = MicroOp(id: 107, signature: "int, int -> int", joins: false, features: 0)
    t[.pow_double] = MicroOp(id: 108, signature: "double, double -> double", joins: false, features: 1)
    t[.sqrt_double] = MicroOp(id: 109, signature: "double -> double", joins: false, features: 1)
    t[.int_of_int] = MicroOp(id: 110, signature: "int -> int", joins: false, features: 0)
    t[.int_of_double] = MicroOp(id: 111, signature: "double -> int", joins: false, features: 1)
    t[.int_of_string] = MicroOp(id: 112, signature: "string -> int", joins: false, features: 2)
    t[.double_of_double] = MicroOp(id: 113, signature: "double -> double", joins: false, features: 1)
    t[.double_of_string] = MicroOp(id: 114, signature: "string -> double", joins: false, features: 3)
    t[.string_of_bool] = MicroOp(id: 115, signature: "bool -> string", joins: false, features: 2)
    t[.string_of_int] = MicroOp(id: 116, signature: "int -> string", joins: false, features: 2)
    t[.string_of_double] = MicroOp(id: 117, signature: "double -> string", joins: false, features: 3)
    t[.string_of_string] = MicroOp(id: 118, signature: "string -> string", joins: false, features: 2)
    return t
}()
private let microOpsHash: UInt32 = 0x19034E69

// The numbers in bytecode, from spec/bytecode.json.
private let format = 1

/// A type as bytecode numbers it: these, the records from `firstRecord` in declaration order, and `list1` more
/// for each list around one. The item of an empty list is 0.
private struct MicroType: Equatable {
    static let bool = MicroType(1)
    static let int = MicroType(2)
    static let double = MicroType(3)
    static let string = MicroType(4)
    static let firstRecord = 5
    static let list1 = 0x10000

    let number: Int
    init(_ number: Int) { self.number = number }

    var depth: Int { number / MicroType.list1 }
    var base: MicroType { MicroType(number % MicroType.list1) }
    var item: MicroType { MicroType(depth > 0 ? number - MicroType.list1 : 0) }
    /// The index of the record this is, or is a list of; or nil.
    var recordIndex: Int? { base.number >= MicroType.firstRecord ? base.number - MicroType.firstRecord : nil }
    var isRecord: Bool { depth == 0 && recordIndex != nil }
}

/// Instructions: one byte, then operands.
private enum Ins: UInt8 {
    case `ret` = 0
    case `true` = 1
    case `false` = 2
    case `constI` = 3
    case `constD` = 4
    case `load` = 5
    case `store` = 6
    case `jump` = 7
    case `jumpIfFalse` = 8
    case `and` = 9
    case `or` = 10
    case `toDouble` = 11
    case `call` = 12
    case `nop` = 13
    case `field` = 14
    case `fieldRef` = 15
    case `list` = 16
    case `iterBegin` = 17
    case `iterNext` = 18
    case `iterStep` = 19
    case `iterEnd` = 20
    case `constS` = 21
    case `host` = 22
    case `storeFree` = 23
    case `storeMove` = 24
}

private enum Order {
    static let double = 0
    static let int = 1
    static let string = 2
}

private enum Move {
    static let string = 0
    static let list = 1
}

/// The target's features, as bits in the masks in microOps.
private enum Feature {
    static let doubles = 1
    static let strings = 2
    static let lists = 4
    static let dates = 8
}

/// The operators that are loops, as ITER_* instructions number them.
private let iterKinds: [Op: Int] = [
    .map: 0,
    .filter: 1,
    .all: 2,
    .any: 3,
    .count: 4,
    .sort_by: 5,
]

/// Bytes, little-endian.
private struct Bytes {
    private(set) var data: [UInt8] = []
    var count: Int { data.count }

    mutating func put<T: FixedWidthInteger>(_ v: T) {
        withUnsafeBytes(of: v.littleEndian) { data.append(contentsOf: $0) }
    }

    /// v in as many bytes as T has; the caller checks that it fits.
    mutating func put<T: FixedWidthInteger>(_ v: Int, as type: T.Type) { put(T(truncatingIfNeeded: v)) }

    mutating func put(bytes: some Sequence<UInt8>) { data.append(contentsOf: bytes) }

    /// A u16 byte count and the text as UTF-8.
    mutating func put(text: String) {
        put(text.utf8.count, as: UInt16.self)
        put(bytes: text.utf8)
    }

    /// Overwrites the two bytes at `at`.
    mutating func patch(_ at: Int, _ v: Int) {
        data[at] = UInt8(truncatingIfNeeded: v)
        data[at + 1] = UInt8(truncatingIfNeeded: v >> 8)
    }

    /// CRC-32 (IEEE) of everything so far.
    var crc32: UInt32 {
        ~data.reduce(~0) { crc, byte in
            (0..<8).reduce(crc ^ UInt32(byte)) { c, _ in c >> 1 ^ (c & 1 == 0 ? 0 : 0xEDB8_8320) }
        }
    }
}

/// A record laid out as micro-jet does: its fields in declaration order, one cell each, except that a record
/// field takes the cells of that record inline.
private struct Layout {
    let name: String
    let fields: [(name: String, type: MicroType)]
    var offsets: [Int] = []
    var cells: [MicroType] = []
    /// How deep the record's data can nest, lists included, capped at the depth limit.
    var height = 1
}

private struct BytecodeWriter {
    private struct Host {
        let name: String
        let signature: String
        let params: [MicroType]
        let ret: MicroType
    }

    private let program: Loaded
    private let target: JetTarget
    private let recordNames: [String]
    private let firstLambda: Int
    private var layouts: [Layout] = []
    private var hosts: [Host] = []
    private var code = Bytes()
    private var height = 0
    private var maxHeight = 0
    private var lambdas = 0

    init(_ program: Loaded, _ target: JetTarget) throws {
        self.program = program
        self.target = target
        recordNames = program.records.map(\.name)
        firstLambda = program.inputs.count + program.steps.count
        layouts = try program.records.map { r in
            Layout(name: r.name, fields: try r.fields.map { ($0.name, try microType($0.type)) })
        }
        try layOut()
    }

    // ---------------------------------------------------------------- types and features

    private func microType(_ type: String) throws -> MicroType {
        var t = type
        var lists = 0
        while Lang.isList(t) {
            t = Lang.element(t)
            lists += 1
        }
        let base: Int
        switch t {
        case "?": base = 0
        case "bool": base = MicroType.bool.number
        case "int": base = MicroType.int.number
        case "double": base = MicroType.double.number
        case "string": base = MicroType.string.number
        default:
            guard let i = recordNames.firstIndex(of: t) else { throw Unsupported(BytecodeMsg.unsupported_type(t)) }
            base = MicroType.firstRecord + i
        }
        return MicroType(lists * MicroType.list1 + base)
    }

    /// Refuses the rule if the target leaves out a feature in the mask `needs`, numbered as in microOps.
    private func need(_ needs: Int) throws {
        let features = [(Feature.doubles, "doubles", "DOUBLES", target.doubles), (Feature.strings, "strings", "STRINGS", target.strings),
                        (Feature.lists, "lists", "LISTS", target.lists), (Feature.dates, "dates", "DATES", target.dates)]
        for (bit, name, macro, has) in features where needs & bit != 0 && !has {
            throw Unsupported(BytecodeMsg.missing_feature(name, macro))
        }
    }

    private func need(_ t: MicroType) throws {
        try need((t.base == .double ? Feature.doubles : 0) | (t.base == .string ? Feature.strings : 0) | (t.depth > 0 ? Feature.lists : 0))
    }

    /// Parameter i of a signature such as "list<T>, int -> T"; nil for a type variable or a lambda.
    private func paramType(_ signature: String, _ i: Int) throws -> MicroType? {
        var params = [""]
        var nested = 0
        for c in signature {
            if c == "-" { break }  // the arrow
            if c == "<" { nested += 1 }
            if c == ">" { nested -= 1 }
            // A lambda's own commas don't separate parameters: "list<T>, fn<T, U>".
            if c == "," && nested == 0 {
                params.append("")
            } else if c != " " {
                params[params.count - 1].append(c)
            }
        }
        guard i < params.count else { return nil }
        var item = params[i]
        while Lang.isList(item) { item = Lang.element(item) }
        return Lang.primitives.contains(item) ? try microType(params[i]) : nil
    }

    private mutating func layOut() throws {
        // Sizes in dependency order: a record only holds records that don't hold it.
        var done = Set<Int>()
        func size(_ r: Int, _ layouts: inout [Layout]) throws {
            if !done.insert(r).inserted { return }
            for (_, t) in layouts[r].fields {
                layouts[r].offsets.append(layouts[r].cells.count)
                if t.isRecord, let inner = t.recordIndex {
                    try size(inner, &layouts)
                    layouts[r].cells += layouts[inner].cells
                } else {
                    layouts[r].cells.append(t)
                }
                if layouts[r].cells.count > 0xFFFF { throw Unsupported(BytecodeMsg.record_too_large()) }
            }
        }
        for r in layouts.indices { try size(r, &layouts) }
        var changed = true
        while changed {
            changed = false
            for r in layouts.indices {
                for (_, t) in layouts[r].fields {
                    let h = min(1 + t.depth + (t.recordIndex.map { layouts[$0].height } ?? 0), Lang.maxDepth)
                    if h > layouts[r].height {
                        layouts[r].height = h
                        changed = true
                    }
                }
            }
        }
    }

    // ---------------------------------------------------------------- code

    private mutating func grow(_ by: Int) {
        height += by
        maxHeight = max(maxHeight, height)
    }

    /// An instruction with one-byte operands.
    private mutating func put(_ ins: Ins, _ operands: Int...) {
        code.put(ins.rawValue)
        for b in operands { code.put(b, as: UInt8.self) }
    }

    /// An instruction with a two-byte operand and then one-byte operands; returns where the two bytes are.
    @discardableResult
    private mutating func put16(_ ins: Ins, _ v: Int, _ operands: Int...) throws -> Int {
        if v > 0xFFFF { throw Unsupported.tooLarge }
        code.put(ins.rawValue)
        let at = code.count
        code.put(v, as: UInt16.self)
        for b in operands { code.put(b, as: UInt8.self) }
        return at
    }

    /// Points the two-byte operand at `at` here.
    private mutating func patch(_ at: Int) { code.patch(at, code.count) }

    private func widens(_ from: MicroType, _ to: MicroType?) -> Bool { from.base == .int && to?.base == .double }

    /// Converts the value `offset` places below the top of the stack, if an int has to become a double.
    private mutating func widen(_ from: MicroType, _ to: MicroType?, _ offset: Int) throws {
        if widens(from, to) { try put16(.toDouble, offset, from.depth) }
    }

    /// The code of the arguments, each converted to the type wanted for it.
    private mutating func args(_ nodes: [Node], _ wanted: [MicroType?]) throws {
        var types: [MicroType] = []
        for n in nodes { types.append(try expr(n)) }
        for (k, t) in types.enumerated() { try widen(t, wanted[k], types.count - 1 - k) }
    }

    /// A string literal: stored in the code, 8-byte aligned, behind a CONST_S that skips it.
    private mutating func string(_ s: String) throws {
        let at = (code.count + 5 + 7) & ~7
        let next = at + 8 + s.utf8.count + 1
        if next > 0xFFFF { throw Unsupported.tooLarge }
        try put16(.constS, at)
        code.put(next, as: UInt16.self)
        while code.count < at { code.put(UInt8(0)) }
        code.put(s.utf8.count, as: UInt64.self)
        code.put(bytes: s.utf8)
        code.put(UInt8(0))
    }

    /// Writes the code of one checked expression; returns its type.
    private mutating func expr(_ n: Node) throws -> MicroType {
        let t = try microType(n.type)
        try need(t)
        switch n {
        case let n as LitNode:
            try literal(n.value)
            grow(1)
        case let n as ListNode:
            try args(n.items, n.items.map { _ in t.item })
            try put16(.list, n.items.count)
            grow(1 - n.items.count)
        case let n as GlobalNode:
            try put16(.load, n.slot)
            grow(1)
        case let n as LocalNode:
            try put16(.load, firstLambda + n.slot)
            grow(1)
        case let n as FieldNode:
            let record = layouts[try expr(n.obj).recordIndex!]
            try put16(record.fields[n.index].type.isRecord ? .fieldRef : .field, record.offsets[n.index])
        case let n as CondNode: try cond(n, t)
        case let n as OpNode: try op(n, t)
        case let n as HostNode: try host(n)
        default: throw Unsupported(BytecodeMsg.unsupported_expression())
        }
        return t
    }

    private mutating func literal(_ value: Value) throws {
        switch value {
        case .bool(let b): put(b ? .true : .false)
        case .int(let i):
            put(.constI)
            code.put(i)
        case .double(let d):
            put(.constD)
            code.put(d.bitPattern)
        default: try string(value.string)
        }
    }

    private mutating func cond(_ n: CondNode, _ t: MicroType) throws {
        _ = try expr(n.c)
        let toElse = try put16(.jumpIfFalse, 0)
        grow(-1)
        let h = height
        let a = try expr(n.a)
        // Room to convert the then-branch, in case the result is a double and it is an int.
        if widens(a, t) {
            try widen(a, t, 0)
        } else {
            for _ in 0..<4 { put(.nop) }
        }
        let toEnd = try put16(.jump, 0)
        patch(toElse)
        height = h
        try widen(try expr(n.b), t, 0)
        patch(toEnd)
    }

    private mutating func op(_ n: OpNode, _ t: MicroType) throws {
        if n.op == .logical_and || n.op == .logical_or {
            // && and ||: skip the right side when the left decides
            _ = try expr(n.args[0])
            let toEnd = try put16(n.op == .logical_and ? .and : .or, 0)
            grow(-1)
            _ = try expr(n.args[1])
            patch(toEnd)
            return
        }
        guard let micro = microOps[n.op] else { throw Unsupported(BytecodeMsg.unsupported_op(n.op)) }
        try need(micro.features)
        if n.args.count > 1, let lambda = n.args[1] as? LambdaNode { return try loop(n, lambda) }
        try args(n.args, n.args.indices.map { micro.joins ? t : try paramType(micro.signature, $0) })
        try put16(.call, micro.id, n.args.count)
        grow(1 - n.args.count)
    }

    /// A lambda call is a loop over the list (SPEC.md, Bytecode).
    private mutating func loop(_ n: OpNode, _ lambda: LambdaNode) throws {
        guard let kind = iterKinds[n.op] else { throw Unsupported(BytecodeMsg.unsupported_op(n.op)) }
        _ = try expr(n.args[0])
        put(.iterBegin, kind)
        grow(2)
        lambdas = max(lambdas, lambda.slot + 1)
        let top = code.count
        try put16(.iterNext, firstLambda + lambda.slot)
        let toEnd = code.count
        code.put(0, as: UInt16.self)
        let body = try expr(lambda.body)
        put(.iterStep, kind, top, top >> 8)
        grow(-1)
        patch(toEnd)
        put(.iterEnd, kind, body.base == .int ? Order.int : body.base == .string ? Order.string : Order.double)
        grow(-2)
    }

    private mutating func host(_ n: HostNode) throws {
        if !target.hostFunctions {
            throw Unsupported(BytecodeMsg.missing_host_functions(n.name))
        }
        let index = try hosts.firstIndex { $0.name == n.name } ?? register(n)
        try args(n.args, hosts[index].params)
        try put16(.host, index, n.args.count)
        grow(1 - n.args.count)
    }

    private mutating func register(_ n: HostNode) throws -> Int {
        let (params, ret) = try Loader.parseSignature(n.name, n.fn.signature, recordNames)
        let host = Host(name: n.name, signature: n.fn.signature, params: try params.map(microType), ret: try microType(ret))
        for t in host.params + [host.ret] { try need(t) }
        hosts.append(host)
        return hosts.count - 1
    }

    /// Stores a step's value. One that is a bool, int or double holds no memory, so what the step made on the
    /// way can go; a string or a list of those is one block, moved down.
    private mutating func store(_ t: MicroType, _ slot: Int) throws {
        let scalar = [.bool, .int, .double].contains(t.base)
        if scalar && t.depth == 0 {
            try put16(.storeFree, slot)
        } else if t == .string {
            try put16(.storeMove, slot, Move.string)
        } else if scalar && t.depth == 1 {
            try put16(.storeMove, slot, Move.list)
        } else {
            try put16(.store, slot)
        }
    }

    // ---------------------------------------------------------------- the file

    mutating func write(sourceHash: UInt64) throws -> [UInt8] {
        for r in layouts { for (_, t) in r.fields { try need(t) } }

        // Input defaults first, each ending in STORE and RET; then the steps, in dependency order.
        let inputTypes = try program.inputs.map { try microType($0.type) }
        for t in inputTypes { try need(t) }
        var defaults: [Int] = []
        for (slot, input) in program.inputs.enumerated() {
            guard let fallback = input.fallback else {
                defaults.append(-1)
                continue
            }
            defaults.append(code.count)
            height = 0
            try widen(try expr(fallback), inputTypes[slot], 0)
            try put16(.store, slot)
            put(.ret)
        }
        let mainPC = code.count
        var types = inputTypes
        for step in program.steps {
            height = 0
            let t = try expr(step)
            try store(t, types.count)
            types.append(t)
        }
        put(.ret)
        if code.count > 0xFFFF { throw Unsupported.tooLarge }
        let counts = [layouts.count, program.inputs.count, program.outputs.count, firstLambda + lambdas, maxHeight]
        if counts.contains(where: { $0 > 0xFFFF }) { throw Unsupported(BytecodeMsg.tables_too_large()) }

        var out = Bytes()
        out.put(bytes: "JETB".utf8)
        out.put(format, as: UInt8.self)
        out.put(UInt8(0))  // the code's address mod 8 when compiled: string literals are aligned to it
        out.put(UInt16(0))
        out.put(microOpsHash)
        out.put(sourceHash)
        out.put(JetProgram.version.utf8.count, as: UInt8.self)
        out.put(bytes: JetProgram.version.utf8)
        for n in counts { out.put(n, as: UInt16.self) }
        out.put(mainPC, as: UInt32.self)
        out.put(code.count, as: UInt32.self)
        for r in layouts {
            out.put(text: r.name)
            out.put(r.fields.count, as: UInt16.self)
            out.put(r.cells.count, as: UInt16.self)
            out.put(r.height, as: UInt8.self)
            for (field, offset) in zip(r.fields, r.offsets) {
                out.put(text: field.name)
                out.put(field.type.number, as: UInt32.self)
                out.put(offset, as: UInt16.self)
            }
            for t in r.cells { out.put(t.number, as: UInt32.self) }
        }
        for (slot, input) in program.inputs.enumerated() {
            out.put(text: input.name)
            out.put(inputTypes[slot].number, as: UInt32.self)
            out.put(slot, as: UInt16.self)
            out.put(defaults[slot], as: Int32.self)
        }
        for o in program.outputs {
            out.put(text: o.name)
            out.put(types[o.slot].number, as: UInt32.self)
            out.put(o.slot, as: UInt16.self)
        }
        out.put(hosts.count, as: UInt16.self)
        for h in hosts {
            out.put(text: h.name)
            out.put(text: h.signature)
            out.put(h.params.count, as: UInt8.self)
            for p in h.params { out.put(p.number, as: UInt32.self) }
            out.put(h.ret.number, as: UInt32.self)
        }
        out.put(bytes: code.data)
        out.put(out.crc32)
        return out.data
    }
}
