// Jet, https://github.com/hansbinderup/jet. Copyright (c) 2026 Hans Binderup. SPDX-License-Identifier: MIT
// GENERATED from spec/jet.spec.json and langs/swift/ by generator/generate.py. Do not edit.
//
// Jet runtime for Swift: iOS 13+, macOS 10.15+, tvOS, watchOS, visionOS and Linux. Loads a Jet
// program (the hand-written JSON), checks it once, and evaluates it against inputs. No dependencies.
//
//   let program = try JetProgram(rulesJSON)       // throws JetError if the rules are invalid
//   let outputs = try program.evaluate(inputs)    // throws JetRuntimeError
import Foundation

// ------------------------------------------------------------------ JSON values

/// A JSON value: what goes into a program and comes out of it.
///
/// Write one as a literal, or wrap a variable in its case:
///
/// ```swift
/// let order: JetValue = ["price": .double(price), "qty": 2, "tags": ["new"], "note": .null]
/// order["tags"]?[0]?.stringValue   // "new"
/// ```
///
/// It is `Codable`, so it can stand for free-form JSON inside your own types.
public enum JetValue: Hashable, Sendable {
    case null
    case bool(Bool)
    case int(Int64)
    case double(Double)
    case string(String)
    case list([JetValue])
    case object(JetObject)

    /// The value of a `.bool`, or nil.
    public var boolValue: Bool? {
        if case .bool(let b) = self { return b }
        return nil
    }

    /// The value of an `.int`, or of a `.double` that holds a whole number; otherwise nil.
    public var intValue: Int64? {
        switch self {
        case .int(let i): return i
        case .double(let d) where isWholeInt(d): return Int64(d)
        default: return nil
        }
    }

    /// The value of a `.double` or `.int`, or nil.
    public var doubleValue: Double? {
        switch self {
        case .double(let d): return d
        case .int(let i): return Double(i)
        default: return nil
        }
    }

    /// The value of a `.string`, or nil.
    public var stringValue: String? {
        if case .string(let s) = self { return s }
        return nil
    }

    /// The items of a `.list`, or nil.
    public var listValue: [JetValue]? {
        if case .list(let xs) = self { return xs }
        return nil
    }

    /// The members of an `.object`, or nil.
    public var objectValue: JetObject? {
        if case .object(let o) = self { return o }
        return nil
    }

    /// The member of an `.object` with this key, or nil if there is none.
    public subscript(key: String) -> JetValue? { objectValue?[key] }

    /// The item of a `.list` at this index, or nil if there is none.
    public subscript(index: Int) -> JetValue? {
        guard case .list(let xs) = self, xs.indices.contains(index) else { return nil }
        return xs[index]
    }
}

// Not ExpressibleByNilLiteral: in `let v: JetValue? = known ? nil : x`, nil would then mean .null.
extension JetValue: ExpressibleByBooleanLiteral, ExpressibleByIntegerLiteral, ExpressibleByFloatLiteral,
                    ExpressibleByStringInterpolation, ExpressibleByArrayLiteral, ExpressibleByDictionaryLiteral {
    public init(booleanLiteral value: Bool) { self = .bool(value) }
    public init(integerLiteral value: Int64) { self = .int(value) }
    public init(floatLiteral value: Double) { self = .double(value) }
    public init(stringLiteral value: String) { self = .string(value) }
    public init(arrayLiteral elements: JetValue...) { self = .list(elements) }
    /// A repeated key keeps the last value.
    public init(dictionaryLiteral elements: (String, JetValue)...) { self = .object(JetObject(elements)) }
}

extension JetValue: CustomStringConvertible {
    /// Parses JSON text. A number becomes `.int` if it has no fraction or exponent and fits, otherwise `.double`.
    ///
    /// - Throws: ``JetRuntimeError`` if the text is not valid JSON.
    public init(json text: String) throws {
        do {
            self = try JSONReader.read(text)
        } catch let e as BadJSON {
            throw fail(Msg.not_json(e.message).text)
        }
    }

    /// The value as compact JSON text. NaN and infinities, which JSON cannot hold, become `null`.
    public var json: String {
        var out: [UInt8] = []
        JSONWriter.write(self, to: &out)
        return String(decoding: out, as: UTF8.self)
    }

    /// The same as ``json``.
    public var description: String { json }
}

extension JetValue: Codable {
    private struct MemberKey: CodingKey {
        let stringValue: String
        var intValue: Int? { nil }
        init(stringValue: String) { self.stringValue = stringValue }
        init?(intValue: Int) { nil }
    }

    public init(from decoder: any Decoder) throws {
        if let c = try? decoder.container(keyedBy: MemberKey.self) {
            self = .object(JetObject(try c.allKeys.map { ($0.stringValue, try c.decode(JetValue.self, forKey: $0)) }))
            return
        }
        if var c = try? decoder.unkeyedContainer() {
            var items: [JetValue] = []
            while !c.isAtEnd { items.append(try c.decode(JetValue.self)) }
            self = .list(items)
            return
        }
        let c = try decoder.singleValueContainer()
        if c.decodeNil() {
            self = .null
        } else if let b = try? c.decode(Bool.self) {
            self = .bool(b)
        } else if let i = try? c.decode(Int64.self) {
            self = .int(i)
        } else if let d = try? c.decode(Double.self) {
            self = .double(d)
        } else {
            self = .string(try c.decode(String.self))
        }
    }

    public func encode(to encoder: any Encoder) throws {
        switch self {
        case .object(let o):
            var c = encoder.container(keyedBy: MemberKey.self)
            for (key, value) in o { try c.encode(value, forKey: MemberKey(stringValue: key)) }
        case .list(let xs):
            var c = encoder.unkeyedContainer()
            for x in xs { try c.encode(x) }
        default:
            var c = encoder.singleValueContainer()
            switch self {
            case .bool(let b): try c.encode(b)
            case .int(let i): try c.encode(i)
            case .double(let d): try c.encode(d)
            case .string(let s): try c.encode(s)
            default: try c.encodeNil()
            }
        }
    }
}

/// The members of a JSON object, in order. Use it like a dictionary:
///
/// ```swift
/// var inputs: JetObject = ["country": "DK"]
/// inputs["total"] = .double(total)
/// ```
///
/// Unlike `[String: JetValue]` it keeps the order of its keys, and tells keys apart that Swift calls
/// equal but JSON does not, such as `"é"` written as one code point or as two.
public struct JetObject: Sendable {
    /// The keys and where they are. Never changes, so all the records of one type share it.
    final class Shape: Sendable {
        let keys: [String]
        private let index: [ExactKey: Int]?

        init(_ keys: [String]) {
            self.keys = keys
            // A few keys are found faster by looking at each.
            index = keys.count <= 8 ? nil : Dictionary(uniqueKeysWithValues: keys.enumerated().map { (ExactKey($1), $0) })
        }

        func find(_ key: String) -> Int? {
            if let index { return index[ExactKey(key)] }
            return keys.firstIndex { sameString($0, key) }
        }
    }

    private(set) var shape: Shape
    private(set) var values: [JetValue]

    init(shape: Shape, values: [JetValue]) {
        self.shape = shape
        self.values = values
    }

    /// No members.
    public init() { self.init(shape: Shape([]), values: []) }

    /// The given members in order; a repeated key keeps the last value.
    public init(_ members: some Sequence<(String, JetValue)>) {
        self.init(keys: members.map(\.0), values: members.map(\.1))
    }

    init(keys: [String], values: [JetValue]) {
        var last: [ExactKey: Int] = [:]
        if keys.count > 8 || keys.indices.contains(where: { i in keys[..<i].contains { sameString($0, keys[i]) } }) {
            for (i, key) in keys.enumerated() { last[ExactKey(key)] = i }
        }
        if last.isEmpty || last.count == keys.count {
            self.init(shape: Shape(keys), values: values)
            return
        }
        var seen = Set<ExactKey>()
        let kept = keys.filter { seen.insert(ExactKey($0)).inserted }
        self.init(shape: Shape(kept), values: kept.map { values[last[ExactKey($0)]!] })
    }

    /// The members of a dictionary, sorted by key.
    public init(_ members: [String: JetValue]) {
        self.init(members.sorted { compareStrings($0.key, $1.key) < 0 }.map { ($0.key, $0.value) })
    }

    /// The keys, in order.
    public var keys: [String] { shape.keys }

    /// The value for a key, or nil if there is none. Setting nil removes the member; set `.null` to store a JSON null.
    public subscript(key: String) -> JetValue? {
        get { shape.find(key).map { values[$0] } }
        set {
            var keys = shape.keys
            switch (shape.find(key), newValue) {
            case (let i?, let v?):
                values[i] = v
                return
            case (let i?, nil):
                keys.remove(at: i)
                values.remove(at: i)
            case (nil, let v?):
                keys.append(key)
                values.append(v)
            case (nil, nil):
                return
            }
            shape = Shape(keys)
        }
    }

    /// The value for a key, which is probably at this position.
    func member(_ key: String, near i: Int) -> JetValue? {
        i < values.count && sameString(shape.keys[i], key) ? values[i] : self[key]
    }

    /// The members as a dictionary.
    public var dictionary: [String: JetValue] { Dictionary(map { ($0.key, $0.value) }, uniquingKeysWith: { $1 }) }
}

extension JetObject: RandomAccessCollection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { values.count }
    public subscript(position: Int) -> (key: String, value: JetValue) { (shape.keys[position], values[position]) }
}

extension JetObject: ExpressibleByDictionaryLiteral {
    /// A repeated key keeps the last value.
    public init(dictionaryLiteral elements: (String, JetValue)...) { self.init(elements) }
}

extension JetObject: Hashable {
    /// Whether both have the same keys with equal values, in any order.
    public static func == (a: JetObject, b: JetObject) -> Bool {
        a.count == b.count && a.allSatisfy { b[$0.key] == $0.value }
    }

    public func hash(into hasher: inout Hasher) {
        var sum = 0
        for (key, value) in self {
            var h = Hasher()
            h.combine(ExactKey(key))
            h.combine(value)
            sum ^= h.finalize()
        }
        hasher.combine(sum)
    }
}

extension JetObject: CustomStringConvertible {
    /// The object as compact JSON text, as ``JetValue/json``.
    public var json: String { JetValue.object(self).json }

    /// The same as ``json``.
    public var description: String { json }
}

extension JetObject: Codable {
    public init(from decoder: any Decoder) throws {
        guard case .object(let o) = try JetValue(from: decoder) else {
            throw DecodingError.typeMismatch(JetObject.self, .init(codingPath: decoder.codingPath, debugDescription: Msg.expected_object().text))
        }
        self = o
    }

    public func encode(to encoder: any Encoder) throws { try JetValue.object(self).encode(to: encoder) }
}

// ------------------------------------------------------------------ errors

/// One problem found while loading a program.
public struct JetProblem: Hashable, Codable, Sendable {
    /// Stable category, such as `syntax`, `unknown_name` or `type_mismatch` (see SPEC.md, "Validation").
    public var code: String
    /// What is wrong, without the location.
    public var message: String
    /// Where in the program: `program`, `types.Item.qty`, `inputs.total`, `steps.fee`, `outputs[0]`.
    public var path: String
    /// 1-based line in the expression, or nil if the problem isn't in one.
    public var line: Int?
    /// 1-based column in the expression, counted in Unicode scalars, or nil if the problem isn't in one.
    public var column: Int?
    /// A suggestion such as `did you mean 'total'?`, or nil.
    public var hint: String?
}

/// The program is invalid (syntax, unknown name, type mismatch, ...).
public struct JetError: Error, Sendable, CustomStringConvertible, LocalizedError {
    /// Every problem found while loading. Never empty.
    public let problems: [JetProblem]

    /// The first problem's category, such as `syntax` or `unknown_name`.
    public var code: String { problems[0].code }

    /// The first problem with its location: `steps.total, column 7: unknown name 'x'`.
    public var message: String {
        let p = problems[0]
        let line = p.line.map { $0 > 1 ? ", line \($0)" : "" } ?? ""
        let column = p.column.map { ", column \($0)" } ?? ""
        return p.path.isEmpty ? p.message : "\(p.path)\(line)\(column): \(p.message)"
    }

    public var description: String { message }
    public var errorDescription: String? { message }
}

/// What is wrong with a program, and its error code.
struct LoadMessage {
    let code: String
    let text: String
}

/// Every error message, from spec/messages.json.
enum Msg {
    static func not_json(_ reason: Any) -> LoadMessage { LoadMessage(code: "invalid_json", text: "not valid JSON: \(reason)") }
    static func expected_object() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected an object") }
    static func unknown_key(_ key: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "unknown key '\(key)'") }
    static func wrong_version() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected \"jet\": \"0.1\"") }
    static func invalid_name(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "invalid name '\(name)'") }
    static func duplicate_name(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "'\(name)' is declared more than once") }
    static func builtin_type(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "'\(name)' is a built-in type") }
    static func invalid_field_name(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "invalid field name '\(name)'") }
    static func expected_field_type() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected a type string") }
    static func expected_input_type() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected a type string, e.g. \"int\" or \"bool = false\"") }
    static func expected_expression() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected an expression string") }
    static func expected_names() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected a list of names") }
    static func expected_name() -> LoadMessage { LoadMessage(code: "invalid_program", text: "expected a name") }
    static func duplicate_output(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "'\(name)' is listed twice") }
    static func invalid_type(_ text: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "invalid type '\(text)'") }
    static func type_too_deep(_ text: Any) -> LoadMessage { LoadMessage(code: "invalid_program", text: "type '\(text)' is nested too deeply (more than 100 levels)") }
    static func list_type_too_deep() -> LoadMessage { LoadMessage(code: "invalid_program", text: "list type is nested too deeply (more than 100 levels)") }
    static func records_too_deep() -> LoadMessage { LoadMessage(code: "invalid_program", text: "records are nested too deeply (more than 100 levels)") }
    static func invalid_number(_ text: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "invalid number '\(text)'") }
    static func leading_zero(_ text: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "invalid number '\(text)' (leading zero)") }
    static func double_literal_range(_ text: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "double literal out of range: \(text)") }
    static func int_literal_range(_ text: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "integer literal out of range: \(text)") }
    static func unterminated_string() -> LoadMessage { LoadMessage(code: "syntax", text: "unterminated string") }
    static func invalid_unicode_escape() -> LoadMessage { LoadMessage(code: "syntax", text: "invalid \\u escape, expected \\u{XXXX}") }
    static func invalid_escape(_ character: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "invalid escape '\\\(character)'") }
    static func unexpected_character(_ character: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "unexpected character '\(character)'") }
    static func unexpected_space(_ name: Any, _ code: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "unexpected \(name) (U+\(code)); use a normal space") }
    static func expression_too_deep() -> LoadMessage { LoadMessage(code: "syntax", text: "expression is nested too deeply (more than 100 levels)") }
    static func expected_token(_ token: Any, _ found: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "expected '\(token)' but found '\(found)'") }
    static func expected_member(_ found: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "expected a name after '.' but found '\(found)'") }
    static func unexpected_token(_ found: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "unexpected '\(found)'") }
    static func unexpected_end() -> LoadMessage { LoadMessage(code: "syntax", text: "unexpected end of expression") }
    static func unexpected_lambda() -> LoadMessage { LoadMessage(code: "syntax", text: "unexpected lambda") }
    static func no_chaining(_ first: Any, _ second: Any) -> LoadMessage { LoadMessage(code: "syntax", text: "'\(first)' and '\(second)' do not chain; use parentheses or &&") }
    static func list_items_differ(_ first: Any, _ second: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "list items have different types: \(first) and \(second)") }
    static func branches_differ(_ first: Any, _ second: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "'then' and 'else' have different types: \(first) and \(second)") }
    static func condition_not_bool(_ actual: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "condition must be bool, got \(actual)") }
    static func unknown_item_type() -> LoadMessage { LoadMessage(code: "type_mismatch", text: "cannot infer the element type of '[]' here") }
    static func no_method(_ name: Any, _ actual: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "no '\(name)' method for \(actual)") }
    static func no_host_method(_ name: Any, _ actual: Any, _ signature: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "no '\(name)' method for \(actual); expected \(signature)") }
    static func no_operator(_ token: Any, _ actual: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "cannot apply '\(token)' to \(actual)") }
    static func wrong_lambda_result(_ name: Any, _ expected: Any, _ actual: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "'\(name)' needs a lambda returning \(expected), got \(actual)") }
    static func wrong_default_type(_ expected: Any, _ actual: Any) -> LoadMessage { LoadMessage(code: "type_mismatch", text: "expected \(expected) but got \(actual)") }
    static func unknown_name(_ name: Any) -> LoadMessage { LoadMessage(code: "unknown_name", text: "unknown name '\(name)'") }
    static func unknown_type(_ name: Any) -> LoadMessage { LoadMessage(code: "unknown_type", text: "unknown type '\(name)'") }
    static func unknown_method(_ name: Any) -> LoadMessage { LoadMessage(code: "unknown_method", text: "unknown method '\(name)'") }
    static func unknown_field(_ record: Any, _ name: Any) -> LoadMessage { LoadMessage(code: "unknown_field", text: "\(record) has no field '\(name)'") }
    static func not_constant(_ name: Any) -> LoadMessage { LoadMessage(code: "not_constant", text: "a default value must be a literal, but uses '\(name)'") }
    static func shadowing(_ name: Any) -> LoadMessage { LoadMessage(code: "shadowing", text: "lambda parameter '\(name)' shadows an existing name") }
    static func no_arguments(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_call", text: "'\(name)' needs at least one argument") }
    static func host_lambda(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_call", text: "'\(name)' is a host function and cannot take a lambda") }
    static func circular_reference(_ path: Any) -> LoadMessage { LoadMessage(code: "cycle", text: "circular reference: \(path)") }
    static func record_cycle(_ path: Any) -> LoadMessage { LoadMessage(code: "cycle", text: "record cycle: \(path)") }
    static func function_name() -> LoadMessage { LoadMessage(code: "invalid_function", text: "invalid name") }
    static func function_builtin(_ name: Any) -> LoadMessage { LoadMessage(code: "invalid_function", text: "'\(name)' is a built-in method and cannot be replaced") }
    static func function_signature() -> LoadMessage { LoadMessage(code: "invalid_function", text: "expected a signature like \"string, string -> bool\"") }
    static func function_parameters() -> LoadMessage { LoadMessage(code: "invalid_function", text: "needs at least one parameter (the value it is called on)") }
    static func inputs_not_object() -> String { "inputs must be an object" }
    static func inputs_not_json(_ reason: Any) -> String { "inputs: not valid JSON: \(reason)" }
    static func missing_input(_ name: Any) -> String { "missing input '\(name)'" }
    static func expected_value(_ expected: Any) -> String { "expected \(expected)" }
    static func missing_field(_ name: Any) -> String { "missing field '\(name)'" }
    static func value_too_deep(_ levels: some BinaryInteger) -> String { "nested too deeply (more than \(levels) levels)" }
    static func too_much_work(_ limit: some BinaryInteger) -> String { "the rule does more work than its limit of \(limit)" }
    static func function_failed(_ name: Any, _ reason: Any) -> String { "\(name)() failed: \(reason)" }
    static func integer_overflow() -> String { "integer overflow" }
    static func division_by_zero() -> String { "division by zero" }
    static func modulo_by_zero() -> String { "modulo by zero" }
    static func index_out_of_range(_ index: some BinaryInteger, _ size: some BinaryInteger) -> String { "index \(index) out of range for list of size \(size)" }
    static func empty_list(_ what: Any) -> String { "\(what): empty list" }
    static func negative_count(_ what: Any, _ count: some BinaryInteger) -> String { "\(what): negative count \(count)" }
    static func substring_range(_ start: some BinaryInteger, _ end: some BinaryInteger, _ length: some BinaryInteger) -> String { "substring(\(start), \(end)) out of range for a string of length \(length)" }
    static func empty_search() -> String { "replace(): empty search string" }
    static func time_range(_ what: Any, _ time: some BinaryInteger) -> String { "\(what): time \(time) is outside years 0000-9999" }
    static func invalid_time(_ text: Any) -> String { "time('\(text)'): not an ISO 8601 date such as 2026-12-18 or 2026-12-18T09:30:00Z" }
    static func add_months_range() -> String { "add_months(): result is outside years 0000-9999" }
    static func json_index_null(_ index: some BinaryInteger) -> String { "json [\(index)]: got null" }
    static func json_index_type(_ index: some BinaryInteger, _ kind: Any) -> String { "json [\(index)]: expected an array, got \(kind)" }
    static func json_member_null(_ key: Any) -> String { "json .\(key): got null" }
    static func json_member_type(_ key: Any, _ kind: Any) -> String { "json .\(key): expected an object, got \(kind)" }
    static func json_no_key(_ key: Any) -> String { "json has no key '\(key)'" }
    static func json_size_type(_ kind: Any) -> String { "json size(): expected an array or object, got \(kind)" }
    static func json_get_type(_ key: Any, _ kind: Any) -> String { "json get('\(key)'): expected an object, got \(kind)" }
    static func json_keys_type(_ kind: Any) -> String { "json keys(): expected an object, got \(kind)" }
    static func json_conversion(_ method: Any, _ actual: Any) -> String { "json \(method)(): got \(actual)" }
    static func int_range(_ what: Any, _ value: Any) -> String { "\(what): \(value) is out of range for int" }
    static func clamp_range(_ lo: Any, _ hi: Any) -> String { "clamp: lo (\(lo)) is greater than hi (\(hi))" }
    static func round_places(_ places: some BinaryInteger) -> String { "round: \(places) decimal places is out of range (-15..15)" }
    static func pow_exponent(_ exponent: some BinaryInteger, _ number: some BinaryInteger) -> String { "pow: negative exponent \(exponent) for int; use a double, e.g. pow(\(number).0, \(exponent))" }
    static func sqrt_negative(_ value: Any) -> String { "sqrt of negative number \(value)" }
    static func not_an_integer(_ text: Any) -> String { "int: '\(text)' is not an integer" }
    static func integer_text_range(_ text: Any) -> String { "int: '\(text)' is out of range" }
    static func not_a_number(_ text: Any) -> String { "double: '\(text)' is not a number" }
    static func number_text_range(_ text: Any) -> String { "double: '\(text)' is out of range" }
    static func string_not_finite(_ value: Any) -> String { "string: cannot convert \(value) to string" }
}

// Shared helpers for the Swift runtime. Spliced into Jet.swift by the generator.

/// Evaluation failed: an invalid input, division by zero, an index out of range, a host function threw, ...
public struct JetRuntimeError: Error, Sendable, CustomStringConvertible, LocalizedError {
    /// What went wrong.
    public let message: String
    /// The error a host function threw, or nil.
    public let cause: (any Error)?

    public init(_ message: String, cause: (any Error)? = nil) {
        self.message = message
        self.cause = cause
    }

    public var description: String { message }
    public var errorDescription: String? { message }
}

/// Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it.
struct Missing: Error {
    let message: String
}

func fail(_ message: String) -> JetRuntimeError { JetRuntimeError(message) }

/// What an evaluation may still do (SPEC.md, "Work"), and what is counted for each kind of thing.
final class Work {
    private static let perText: Int64 = 10  // characters
    private var left: Int64
    private let limit: Int64

    init(_ limit: Int64) {
        left = limit
        self.limit = limit
    }

    @inline(__always)
    func spend(_ n: Int64) throws {
        left -= n
        if left < 0 { throw fail(Msg.too_much_work(limit)) }
    }

    /// What a text counts.
    static func of(_ s: String) -> Int64 {
        if s.utf8.count < perText { return 0 }
        return Int64(s.unicodeScalars.count) / perText
    }

    // Each counts an operator's argument and returns it.
    func text(_ s: String) throws -> String {
        try spend(Work.of(s))
        return s
    }
    func items(_ xs: [Value]) throws -> [Value] {
        try spend(Int64(xs.count))
        return xs
    }
    func texts(_ xs: [Value]) throws -> [Value] {
        for x in try items(xs) { try spend(Work.of(x.string)) }
        return xs
    }
}

// Swift compares strings by canonical equivalence: "é" equals "e\u{301}". Jet compares code points,
// as every other runtime does, so nothing here may use == or < on strings that come from a rule or an input.

/// Negative, 0 or positive, by code point (which is the order of the UTF-8 bytes).
func compareStrings(_ a: String, _ b: String) -> Int {
    let fast = a.utf8.withContiguousStorageIfAvailable { x in
        b.utf8.withContiguousStorageIfAvailable { y -> Int in
            let n = min(x.count, y.count)
            let c = n == 0 ? 0 : Int(memcmp(x.baseAddress!, y.baseAddress!, n))
            return c != 0 ? c : x.count - y.count
        }
    }
    if let fast = fast ?? nil { return fast }
    if a.utf8.elementsEqual(b.utf8) { return 0 }
    return a.utf8.lexicographicallyPrecedes(b.utf8) ? -1 : 1
}

@inline(__always)
func sameString(_ a: String, _ b: String) -> Bool {
    // Short strings are stored in place, and copies of a long one share its storage, so equal strings
    // are often the same bits. Different bits say nothing.
    let sameBits = withUnsafeBytes(of: a) { x in withUnsafeBytes(of: b) { y in memcmp(x.baseAddress!, y.baseAddress!, x.count) == 0 } }
    return sameBits || (a.utf8.count == b.utf8.count && compareStrings(a, b) == 0)
}

/// A string as a dictionary key or set element, compared by code point.
struct ExactKey: Hashable {
    let text: String
    init(_ text: String) { self.text = text }
    static func == (a: ExactKey, b: ExactKey) -> Bool { sameString(a.text, b.text) }
    func hash(into h: inout Hasher) {
        if text.utf8.withContiguousStorageIfAvailable({ h.combine(bytes: UnsafeRawBufferPointer($0)) }) == nil {
            h.combine(bytes: UnsafeRawBufferPointer(start: nil, count: 0))
        }
    }
}

/// A double holding a whole number that fits in a 64-bit int. Not -2^63, which is also what -2^63 - 1 is rounded to.
func isWholeInt(_ d: Double) -> Bool {
    d.isFinite && d.rounded(.down) == d && d > -9223372036854775808.0 && d < 9223372036854775808.0
}

/// The shortest text that reads back exactly, formatted like JavaScript (3.0 -> "3", 1e21 -> "1e+21").
func numberText(_ d: Double) -> String {
    if d.isNaN { return "NaN" }
    if d.isInfinite { return d > 0 ? "Infinity" : "-Infinity" }
    if d.rounded(.down) == d && abs(d) < 1e15 { return String(Int64(d)) }
    // Swift writes the shortest digits too, but switches to an exponent elsewhere: 1e+16, 1e-05.
    var digits: [UInt8] = []
    var point = 0  // value = 0.digits * 10^point
    var exponent = 0
    var seenPoint = false
    let written = Array(abs(d).description.utf8)
    for (i, c) in written.enumerated() {
        if c == UInt8(ascii: "e") {
            exponent = Int(String(decoding: written[(i + 1)...], as: UTF8.self))!
            break
        }
        if c == UInt8(ascii: ".") {
            seenPoint = true
            continue
        }
        if digits.isEmpty && c == UInt8(ascii: "0") {
            if seenPoint { point -= 1 }
            continue
        }
        digits.append(c)
        if !seenPoint { point += 1 }
    }
    while digits.last == UInt8(ascii: "0") { digits.removeLast() }
    let n = point + exponent
    let k = digits.count
    func text(_ part: ArraySlice<UInt8>) -> String { String(decoding: part, as: UTF8.self) }
    func zeros(_ count: Int) -> String { String(repeating: "0", count: count) }
    let sign = d < 0 ? "-" : ""
    if k <= n && n <= 21 { return sign + text(digits[...]) + zeros(n - k) }
    if 0 < n && n <= 21 { return sign + text(digits[..<n]) + "." + text(digits[n...]) }
    if -6 < n && n <= 0 { return sign + "0." + zeros(-n) + text(digits[...]) }
    let e = n - 1
    return sign + text(digits[..<1]) + (k > 1 ? "." + text(digits[1...]) : "") + (e < 0 ? "e-" : "e+") + String(abs(e))
}

// ------------------------------------------------------------------ public API

/// A function of the app's own that rules call as a method:
///
/// ```swift
/// JetFunction("string, string -> bool") { args in .bool(args[0].stringValue!.hasSuffix(args[1].stringValue!)) }
/// ```
public struct JetFunction: Sendable {
    /// Parameter types and result; the first parameter is the value the method is called on.
    public let signature: String
    /// The implementation: the arguments in, a value of the result type out. The arguments always have the
    /// types and number that the signature says. An error it throws becomes a ``JetRuntimeError``.
    public let body: @Sendable ([JetValue]) throws -> JetValue

    public init(_ signature: String, _ body: @escaping @Sendable ([JetValue]) throws -> JetValue) {
        self.signature = signature
        self.body = body
    }
}

/// A loaded, checked Jet program. Load once, evaluate many times; one program can evaluate on many threads at once.
public struct JetProgram: Sendable {
    /// The language version this runtime reads: every program must say `"jet": version`.
    public static let version = "0.1"

    /// The work one evaluation may do, unless the program is loaded with another limit.
    public static let defaultMaxWork = 10000000

    let loaded: Loaded
    private let maxWork: Int64

    /// Loads a program from its JSON text.
    ///
    /// - Parameters:
    ///   - functions: functions of the app's own that the rules can call, by name.
    ///   - maxWork: how much work one evaluation may do before it throws ``JetRuntimeError``, so that no rule
    ///     can freeze the app (SPEC.md, "Work").
    /// - Throws: ``JetError`` if the program is invalid.
    public init(_ json: String, functions: [String: JetFunction] = [:], maxWork: Int = defaultMaxWork) throws {
        self.init(try JetProgram.load(json, functions).get(), maxWork)
    }

    /// Loads a program from JSON that is already parsed.
    ///
    /// - Parameters:
    ///   - functions: functions of the app's own that the rules can call, by name.
    ///   - maxWork: how much work one evaluation may do before it throws ``JetRuntimeError``, so that no rule
    ///     can freeze the app (SPEC.md, "Work").
    /// - Throws: ``JetError`` if the program is invalid.
    public init(_ program: JetObject, functions: [String: JetFunction] = [:], maxWork: Int = defaultMaxWork) throws {
        self.init(try Loader(functions).load(.object(program)).get(), maxWork)
    }

    private init(_ loaded: Loaded, _ maxWork: Int) {
        precondition(maxWork >= 0, "Jet: maxWork must be 0 or more")
        self.loaded = loaded
        self.maxWork = Int64(maxWork)
    }

    /// Names of the declared inputs, in declaration order.
    public var inputNames: [String] { loaded.inputs.map(\.name) }

    /// Names of the outputs, in the order the program lists them.
    public var outputNames: [String] { loaded.outputs.map(\.name) }

    /// Evaluates the program. Returns the outputs by name, in the order the program lists them.
    ///
    /// | Jet | in | out |
    /// |---|---|---|
    /// | `bool` | `.bool` | `.bool` |
    /// | `int` | `.int`, or `.double` with a whole number | `.int` |
    /// | `double` | `.double` or `.int` | `.double` |
    /// | `string` | `.string` | `.string` |
    /// | `list<T>` | `.list` | `.list` |
    /// | record | `.object` with the fields by name | `.object` |
    /// | `json` | any value | any value |
    ///
    /// - Throws: ``JetRuntimeError`` if an input is missing or has the wrong type, or a step fails.
    public func evaluate(_ inputs: JetObject = [:]) throws -> JetObject {
        let frame = Frame(globals: loaded.inputs.count + loaded.steps.count, locals: loaded.locals, work: Work(maxWork))
        do {
            for (slot, input) in loaded.inputs.enumerated() {
                if let v = inputs[input.name] {
                    frame.globals[slot] = try input.conv.read(v, input.name)
                } else if let fallback = input.fallback {
                    frame.globals[slot] = try fallback.ev(frame)
                } else {
                    throw fail(Msg.missing_input(input.name))
                }
            }
            for (i, step) in loaded.steps.enumerated() { frame.globals[loaded.inputs.count + i] = try step.ev(frame) }
        } catch let e as Missing {
            throw fail(e.message)
        }
        return JetObject(shape: loaded.outputShape, values: try loaded.outputs.map { try $0.conv.write(frame.globals[$0.slot], frame.work) })
    }

    /// Evaluates the program with its inputs as JSON text. The outputs' ``JetObject/json`` is JSON text again.
    ///
    /// - Throws: ``JetRuntimeError`` if the text is not a JSON object, an input is missing or has the wrong type, or a step fails.
    public func evaluate(json inputs: String) throws -> JetObject {
        do {
            guard case .object(let o) = try JSONReader.read(inputs) else { throw fail(Msg.inputs_not_object()) }
            return try evaluate(o)
        } catch let e as BadJSON {
            throw fail(Msg.inputs_not_json(e.message))
        }
    }

    /// Checks a program and returns every problem, sorted by path and position. Empty means the program loads.
    ///
    /// A problem with the code `invalid_function` is about a bad name or signature in `functions`, not the program.
    public static func validate(_ json: String, functions: [String: JetFunction] = [:]) -> [JetProblem] {
        problems(load(json, functions))
    }

    /// Checks a program that is already parsed. See ``validate(_:functions:)-(String,_)``.
    public static func validate(_ program: JetObject, functions: [String: JetFunction] = [:]) -> [JetProblem] {
        problems(Loader(functions).load(.object(program)))
    }

    private static func load(_ json: String, _ functions: [String: JetFunction]) -> Result<Loaded, JetError> {
        do {
            return Loader(functions).load(try JSONReader.read(json))
        } catch {
            let reason = (error as? BadJSON)?.message ?? "\(error)"
            return .failure(JetError(problems: [JetProblem(code: "invalid_json", message: Msg.not_json(reason).text, path: "program")]))
        }
    }

    private static func problems(_ result: Result<Loaded, JetError>) -> [JetProblem] {
        guard case .failure(let e) = result else { return [] }
        return e.problems
    }
}

// ------------------------------------------------------------------ internal representation

struct Field {
    let name: String
    let type: String
}

struct Input {
    let name: String
    let type: String
    let conv: Conv
    let fallback: Node?
}

struct Output {
    let name: String
    let slot: Int
    let conv: Conv
}

struct Record {
    let name: String
    let fields: [Field]
}

/// A checked program. Nothing in it changes after loading.
final class Loaded: @unchecked Sendable {
    let records: [Record]
    let inputs: [Input]
    let steps: [Node]
    let outputs: [Output]
    let outputShape: JetObject.Shape
    let locals: Int
    private let convs: Conv.Factory  // keeps the converters working

    init(records: [Record], inputs: [Input], steps: [Node], outputs: [Output], locals: Int, convs: Conv.Factory) {
        self.records = records
        self.inputs = inputs
        self.steps = steps
        self.outputs = outputs
        self.locals = locals
        self.convs = convs
        outputShape = JetObject.Shape(outputs.map(\.name))
    }
}

/// A value while evaluating. The checker has worked out every type, so reading it as another kind is a bug in the runtime.
enum Value {
    case bool(Bool)
    case int(Int64)
    case double(Double)
    case string(String)
    case list([Value])
    /// A record's fields, in declaration order.
    case record([Value])
    case json(JetValue)

    var bool: Bool {
        if case .bool(let b) = self { return b }
        wrongKind()
    }
    var int: Int64 {
        if case .int(let i) = self { return i }
        wrongKind()
    }
    /// A number as double: where a double is wanted there may still be an int.
    var num: Double {
        switch self {
        case .double(let d): return d
        case .int(let i): return Double(i)
        default: wrongKind()
        }
    }
    var string: String {
        if case .string(let s) = self { return s }
        wrongKind()
    }
    var list: [Value] {
        if case .list(let xs) = self { return xs }
        wrongKind()
    }
    var fields: [Value] {
        if case .record(let xs) = self { return xs }
        wrongKind()
    }
    var json: JetValue {
        if case .json(let j) = self { return j }
        wrongKind()
    }
    private func wrongKind() -> Never { fatalError("Jet: unexpected \(self); please report this") }

    // Wraps what an operator returns.
    static func of(_ b: Bool) -> Value { .bool(b) }
    static func of(_ i: Int64) -> Value { .int(i) }
    static func of(_ d: Double) -> Value { .double(d) }
    static func of(_ s: String) -> Value { .string(s) }
    static func of(_ xs: [Value]) -> Value { .list(xs) }
    static func of(_ j: JetValue) -> Value { .json(j) }
    static func of(_ v: Value) -> Value { v }
}

/// One evaluation's values: the inputs and steps, and the lambda parameters. And the work it has left.
final class Frame {
    var globals: [Value]
    var locals: [Value]
    let work: Work

    init(globals: Int, locals: Int, work: Work) {
        self.work = work
        self.globals = Array(repeating: .bool(false), count: globals)
        self.locals = Array(repeating: .bool(false), count: locals)
    }
}

/// One name per operator overload, used by the overload table and the evaluator.
enum Op {
    case coalesce_json
    case coalesce_bool
    case coalesce_int
    case coalesce_double
    case coalesce_string
    case logical_or
    case logical_and
    case eq_bool
    case eq_int
    case eq_double
    case eq_string
    case ne_bool
    case ne_int
    case ne_double
    case ne_string
    case lt_int
    case lt_double
    case lt_string
    case le_int
    case le_double
    case le_string
    case gt_int
    case gt_double
    case gt_string
    case ge_int
    case ge_double
    case ge_string
    case in_bool
    case in_int
    case in_double
    case in_string
    case add_int
    case add_double
    case concat_string
    case concat_list
    case sub_int
    case sub_double
    case mul_int
    case mul_double
    case div_int
    case div_double
    case mod_int
    case mod_double
    case logical_not
    case neg_int
    case neg_double
    case index
    case json_at
    case json_key
    case size
    case size_json
    case sum_int
    case sum_double
    case map
    case filter
    case all
    case any
    case count
    case first
    case last
    case reverse
    case take
    case skip
    case sort_int
    case sort_double
    case sort_string
    case sort_by
    case distinct_bool
    case distinct_int
    case distinct_double
    case distinct_string
    case avg_int
    case avg_double
    case join
    case length
    case upper
    case lower
    case trim
    case contains
    case starts_with
    case ends_with
    case index_of
    case substring_from
    case substring
    case replace
    case split
    case time_of_string
    case date_of_time
    case datetime_of_time
    case year
    case month
    case day
    case hour
    case minute
    case second
    case weekday
    case add_days
    case add_months
    case days_between
    case json_get
    case json_has
    case json_keys
    case json_is_null
    case json_as_bool
    case json_as_int
    case json_as_double
    case json_as_string
    case json_as_list
    case abs_int
    case abs_double
    case min_int
    case min_double
    case min_list_int
    case min_list_double
    case max_int
    case max_double
    case max_list_int
    case max_list_double
    case clamp_int
    case clamp_double
    case floor_to_int
    case ceil_to_int
    case round_to_int
    case round_digits
    case pow_int
    case pow_double
    case sqrt_double
    case int_of_int
    case int_of_double
    case int_of_string
    case double_of_double
    case double_of_string
    case string_of_bool
    case string_of_int
    case string_of_double
    case string_of_string
}

/// A checked, typed expression: what the evaluator runs.
class Node {
    let type: String
    init(_ type: String) { self.type = type }
    func ev(_ f: Frame) throws -> Value { fatalError("abstract") }
}

final class LitNode: Node {
    let value: Value
    init(_ value: Value, _ type: String) {
        self.value = value
        super.init(type)
    }
    override func ev(_ f: Frame) -> Value { value }
}

final class ListNode: Node {
    let items: [Node]
    init(_ items: [Node], _ type: String) {
        self.items = items
        super.init(type)
    }
    override func ev(_ f: Frame) throws -> Value { .list(try items.map { try $0.ev(f) }) }
}

final class GlobalNode: Node {
    let slot: Int
    init(_ slot: Int, _ type: String) {
        self.slot = slot
        super.init(type)
    }
    override func ev(_ f: Frame) -> Value { f.globals[slot] }
}

final class LocalNode: Node {
    let slot: Int
    init(_ slot: Int, _ type: String) {
        self.slot = slot
        super.init(type)
    }
    override func ev(_ f: Frame) -> Value { f.locals[slot] }
}

final class FieldNode: Node {
    let obj: Node
    let index: Int
    init(_ obj: Node, _ index: Int, _ type: String) {
        self.obj = obj
        self.index = index
        super.init(type)
    }
    override func ev(_ f: Frame) throws -> Value { try obj.ev(f).fields[index] }
}

final class CondNode: Node {
    let c, a, b: Node
    init(_ c: Node, _ a: Node, _ b: Node, _ type: String) {
        self.c = c
        self.a = a
        self.b = b
        super.init(type)
    }
    override func ev(_ f: Frame) throws -> Value { try c.ev(f).bool ? a.ev(f) : b.ev(f) }
}

/// `x => body`: only ever an argument of an ``OpNode``, which calls it.
final class LambdaNode: Node {
    let slot: Int
    let body: Node
    init(_ slot: Int, _ body: Node) {
        self.slot = slot
        self.body = body
        super.init("fn")
    }
}

final class OpNode: Node {
    typealias Run = (OpNode, Frame) throws -> Value
    let op: Op
    let args: [Node]
    private let run: Run

    init(_ op: Op, _ args: [Node], _ type: String) {
        self.op = op
        self.args = args
        run = OpNode.evaluator(op)
        super.init(type)
    }

    override func ev(_ f: Frame) throws -> Value { try run(self, f) }

    func arg(_ i: Int, _ f: Frame) throws -> Value { try args[i].ev(f) }

    /// Calls the lambda argument i with x.
    func call(_ i: Int, _ x: Value, _ f: Frame) throws -> Value {
        let lambda = unsafeDowncast(args[i], to: LambdaNode.self)
        try f.work.spend(1)
        f.locals[lambda.slot] = x
        return try lambda.body.ev(f)
    }

    // One closure per operator, picked when the program loads. Running them all in one big switch would
    // give that function a stack frame too large for deeply nested rules on an app's background threads.
    private static func evaluator(_ op: Op) -> Run {
        switch op {
        case .coalesce_json: return { n, f in try .of(Ops.coalesce_json({ try n.arg(0, f).json }, { try n.arg(1, f).json })) }
        case .coalesce_bool: return { n, f in try .of(Ops.coalesce_bool({ try n.arg(0, f).json }, { try n.arg(1, f).bool })) }
        case .coalesce_int: return { n, f in try .of(Ops.coalesce_int({ try n.arg(0, f).json }, { try n.arg(1, f).int })) }
        case .coalesce_double: return { n, f in try .of(Ops.coalesce_double({ try n.arg(0, f).json }, { try n.arg(1, f).num })) }
        case .coalesce_string: return { n, f in try .of(Ops.coalesce_string({ try n.arg(0, f).json }, { try n.arg(1, f).string }, f.work)) }
        case .logical_or: return { n, f in try .of(Ops.logical_or(n.arg(0, f).bool, { try n.arg(1, f).bool })) }
        case .logical_and: return { n, f in try .of(Ops.logical_and(n.arg(0, f).bool, { try n.arg(1, f).bool })) }
        case .eq_bool: return { n, f in try .of(Ops.eq_bool(n.arg(0, f).bool, n.arg(1, f).bool)) }
        case .eq_int: return { n, f in try .of(Ops.eq_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .eq_double: return { n, f in try .of(Ops.eq_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .eq_string: return { n, f in try .of(Ops.eq_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .ne_bool: return { n, f in try .of(Ops.ne_bool(n.arg(0, f).bool, n.arg(1, f).bool)) }
        case .ne_int: return { n, f in try .of(Ops.ne_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .ne_double: return { n, f in try .of(Ops.ne_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .ne_string: return { n, f in try .of(Ops.ne_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .lt_int: return { n, f in try .of(Ops.lt_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .lt_double: return { n, f in try .of(Ops.lt_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .lt_string: return { n, f in try .of(Ops.lt_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .le_int: return { n, f in try .of(Ops.le_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .le_double: return { n, f in try .of(Ops.le_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .le_string: return { n, f in try .of(Ops.le_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .gt_int: return { n, f in try .of(Ops.gt_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .gt_double: return { n, f in try .of(Ops.gt_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .gt_string: return { n, f in try .of(Ops.gt_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .ge_int: return { n, f in try .of(Ops.ge_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .ge_double: return { n, f in try .of(Ops.ge_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .ge_string: return { n, f in try .of(Ops.ge_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .in_bool: return { n, f in try .of(Ops.in_bool(n.arg(0, f).bool, f.work.items(n.arg(1, f).list))) }
        case .in_int: return { n, f in try .of(Ops.in_int(n.arg(0, f).int, f.work.items(n.arg(1, f).list))) }
        case .in_double: return { n, f in try .of(Ops.in_double(n.arg(0, f).num, f.work.items(n.arg(1, f).list))) }
        case .in_string: return { n, f in try .of(Ops.in_string(f.work.text(n.arg(0, f).string), f.work.texts(n.arg(1, f).list))) }
        case .add_int: return { n, f in try .of(Ops.add_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .add_double: return { n, f in try .of(Ops.add_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .concat_string: return { n, f in try .of(Ops.concat_string(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .concat_list: return { n, f in try .of(Ops.concat_list(f.work.items(n.arg(0, f).list), f.work.items(n.arg(1, f).list))) }
        case .sub_int: return { n, f in try .of(Ops.sub_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .sub_double: return { n, f in try .of(Ops.sub_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .mul_int: return { n, f in try .of(Ops.mul_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .mul_double: return { n, f in try .of(Ops.mul_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .div_int: return { n, f in try .of(Ops.div_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .div_double: return { n, f in try .of(Ops.div_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .mod_int: return { n, f in try .of(Ops.mod_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .mod_double: return { n, f in try .of(Ops.mod_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .logical_not: return { n, f in try .of(Ops.logical_not(n.arg(0, f).bool)) }
        case .neg_int: return { n, f in try .of(Ops.neg_int(n.arg(0, f).int)) }
        case .neg_double: return { n, f in try .of(Ops.neg_double(n.arg(0, f).num)) }
        case .index: return { n, f in try .of(Ops.index(n.arg(0, f).list, n.arg(1, f).int)) }
        case .json_at: return { n, f in try .of(Ops.json_at(n.arg(0, f).json, n.arg(1, f).int)) }
        case .json_key: return { n, f in try .of(Ops.json_key(n.arg(0, f).json, f.work.text(n.arg(1, f).string))) }
        case .size: return { n, f in try .of(Ops.size(n.arg(0, f).list)) }
        case .size_json: return { n, f in try .of(Ops.size_json(n.arg(0, f).json)) }
        case .sum_int: return { n, f in try .of(Ops.sum_int(f.work.items(n.arg(0, f).list))) }
        case .sum_double: return { n, f in try .of(Ops.sum_double(f.work.items(n.arg(0, f).list))) }
        case .map: return { n, f in try .of(Ops.map(n.arg(0, f).list, { x in try n.call(1, x, f) })) }
        case .filter: return { n, f in try .of(Ops.filter(n.arg(0, f).list, { x in try n.call(1, x, f) })) }
        case .all: return { n, f in try .of(Ops.all(n.arg(0, f).list, { x in try n.call(1, x, f) })) }
        case .any: return { n, f in try .of(Ops.any(n.arg(0, f).list, { x in try n.call(1, x, f) })) }
        case .count: return { n, f in try .of(Ops.count(n.arg(0, f).list, { x in try n.call(1, x, f) })) }
        case .first: return { n, f in try .of(Ops.first(n.arg(0, f).list)) }
        case .last: return { n, f in try .of(Ops.last(n.arg(0, f).list)) }
        case .reverse: return { n, f in try .of(Ops.reverse(f.work.items(n.arg(0, f).list))) }
        case .take: return { n, f in try .of(Ops.take(f.work.items(n.arg(0, f).list), n.arg(1, f).int)) }
        case .skip: return { n, f in try .of(Ops.skip(f.work.items(n.arg(0, f).list), n.arg(1, f).int)) }
        case .sort_int: return { n, f in try .of(Ops.sort_int(f.work.items(n.arg(0, f).list))) }
        case .sort_double: return { n, f in try .of(Ops.sort_double(f.work.items(n.arg(0, f).list))) }
        case .sort_string: return { n, f in try .of(Ops.sort_string(f.work.texts(n.arg(0, f).list))) }
        case .sort_by: return { n, f in try .of(Ops.sort_by(n.arg(0, f).list, { x in try n.call(1, x, f) }, f.work)) }
        case .distinct_bool: return { n, f in try .of(Ops.distinct_bool(f.work.items(n.arg(0, f).list))) }
        case .distinct_int: return { n, f in try .of(Ops.distinct_int(f.work.items(n.arg(0, f).list))) }
        case .distinct_double: return { n, f in try .of(Ops.distinct_double(f.work.items(n.arg(0, f).list))) }
        case .distinct_string: return { n, f in try .of(Ops.distinct_string(f.work.texts(n.arg(0, f).list))) }
        case .avg_int: return { n, f in try .of(Ops.avg_int(f.work.items(n.arg(0, f).list))) }
        case .avg_double: return { n, f in try .of(Ops.avg_double(f.work.items(n.arg(0, f).list))) }
        case .join: return { n, f in try .of(Ops.join(f.work.texts(n.arg(0, f).list), f.work.text(n.arg(1, f).string), f.work)) }
        case .length: return { n, f in try .of(Ops.length(f.work.text(n.arg(0, f).string))) }
        case .upper: return { n, f in try .of(Ops.upper(f.work.text(n.arg(0, f).string))) }
        case .lower: return { n, f in try .of(Ops.lower(f.work.text(n.arg(0, f).string))) }
        case .trim: return { n, f in try .of(Ops.trim(f.work.text(n.arg(0, f).string))) }
        case .contains: return { n, f in try .of(Ops.contains(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string), f.work)) }
        case .starts_with: return { n, f in try .of(Ops.starts_with(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .ends_with: return { n, f in try .of(Ops.ends_with(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string))) }
        case .index_of: return { n, f in try .of(Ops.index_of(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string), f.work)) }
        case .substring_from: return { n, f in try .of(Ops.substring_from(f.work.text(n.arg(0, f).string), n.arg(1, f).int)) }
        case .substring: return { n, f in try .of(Ops.substring(f.work.text(n.arg(0, f).string), n.arg(1, f).int, n.arg(2, f).int)) }
        case .replace: return { n, f in try .of(Ops.replace(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string), f.work.text(n.arg(2, f).string), f.work)) }
        case .split: return { n, f in try .of(Ops.split(f.work.text(n.arg(0, f).string), f.work.text(n.arg(1, f).string), f.work)) }
        case .time_of_string: return { n, f in try .of(Ops.time_of_string(f.work.text(n.arg(0, f).string))) }
        case .date_of_time: return { n, f in try .of(Ops.date_of_time(n.arg(0, f).int)) }
        case .datetime_of_time: return { n, f in try .of(Ops.datetime_of_time(n.arg(0, f).int)) }
        case .year: return { n, f in try .of(Ops.year(n.arg(0, f).int)) }
        case .month: return { n, f in try .of(Ops.month(n.arg(0, f).int)) }
        case .day: return { n, f in try .of(Ops.day(n.arg(0, f).int)) }
        case .hour: return { n, f in try .of(Ops.hour(n.arg(0, f).int)) }
        case .minute: return { n, f in try .of(Ops.minute(n.arg(0, f).int)) }
        case .second: return { n, f in try .of(Ops.second(n.arg(0, f).int)) }
        case .weekday: return { n, f in try .of(Ops.weekday(n.arg(0, f).int)) }
        case .add_days: return { n, f in try .of(Ops.add_days(n.arg(0, f).int, n.arg(1, f).int)) }
        case .add_months: return { n, f in try .of(Ops.add_months(n.arg(0, f).int, n.arg(1, f).int)) }
        case .days_between: return { n, f in try .of(Ops.days_between(n.arg(0, f).int, n.arg(1, f).int)) }
        case .json_get: return { n, f in try .of(Ops.json_get(n.arg(0, f).json, f.work.text(n.arg(1, f).string))) }
        case .json_has: return { n, f in try .of(Ops.json_has(n.arg(0, f).json, f.work.text(n.arg(1, f).string))) }
        case .json_keys: return { n, f in try .of(Ops.json_keys(n.arg(0, f).json, f.work)) }
        case .json_is_null: return { n, f in try .of(Ops.json_is_null(n.arg(0, f).json)) }
        case .json_as_bool: return { n, f in try .of(Ops.json_as_bool(n.arg(0, f).json)) }
        case .json_as_int: return { n, f in try .of(Ops.json_as_int(n.arg(0, f).json)) }
        case .json_as_double: return { n, f in try .of(Ops.json_as_double(n.arg(0, f).json)) }
        case .json_as_string: return { n, f in try .of(Ops.json_as_string(n.arg(0, f).json, f.work)) }
        case .json_as_list: return { n, f in try .of(Ops.json_as_list(n.arg(0, f).json, f.work)) }
        case .abs_int: return { n, f in try .of(Ops.abs_int(n.arg(0, f).int)) }
        case .abs_double: return { n, f in try .of(Ops.abs_double(n.arg(0, f).num)) }
        case .min_int: return { n, f in try .of(Ops.min_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .min_double: return { n, f in try .of(Ops.min_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .min_list_int: return { n, f in try .of(Ops.min_list_int(f.work.items(n.arg(0, f).list))) }
        case .min_list_double: return { n, f in try .of(Ops.min_list_double(f.work.items(n.arg(0, f).list))) }
        case .max_int: return { n, f in try .of(Ops.max_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .max_double: return { n, f in try .of(Ops.max_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .max_list_int: return { n, f in try .of(Ops.max_list_int(f.work.items(n.arg(0, f).list))) }
        case .max_list_double: return { n, f in try .of(Ops.max_list_double(f.work.items(n.arg(0, f).list))) }
        case .clamp_int: return { n, f in try .of(Ops.clamp_int(n.arg(0, f).int, n.arg(1, f).int, n.arg(2, f).int)) }
        case .clamp_double: return { n, f in try .of(Ops.clamp_double(n.arg(0, f).num, n.arg(1, f).num, n.arg(2, f).num)) }
        case .floor_to_int: return { n, f in try .of(Ops.floor_to_int(n.arg(0, f).num)) }
        case .ceil_to_int: return { n, f in try .of(Ops.ceil_to_int(n.arg(0, f).num)) }
        case .round_to_int: return { n, f in try .of(Ops.round_to_int(n.arg(0, f).num)) }
        case .round_digits: return { n, f in try .of(Ops.round_digits(n.arg(0, f).num, n.arg(1, f).int)) }
        case .pow_int: return { n, f in try .of(Ops.pow_int(n.arg(0, f).int, n.arg(1, f).int)) }
        case .pow_double: return { n, f in try .of(Ops.pow_double(n.arg(0, f).num, n.arg(1, f).num)) }
        case .sqrt_double: return { n, f in try .of(Ops.sqrt_double(n.arg(0, f).num)) }
        case .int_of_int: return { n, f in try .of(Ops.int_of_int(n.arg(0, f).int)) }
        case .int_of_double: return { n, f in try .of(Ops.int_of_double(n.arg(0, f).num)) }
        case .int_of_string: return { n, f in try .of(Ops.int_of_string(f.work.text(n.arg(0, f).string))) }
        case .double_of_double: return { n, f in try .of(Ops.double_of_double(n.arg(0, f).num)) }
        case .double_of_string: return { n, f in try .of(Ops.double_of_string(f.work.text(n.arg(0, f).string))) }
        case .string_of_bool: return { n, f in try .of(Ops.string_of_bool(n.arg(0, f).bool)) }
        case .string_of_int: return { n, f in try .of(Ops.string_of_int(n.arg(0, f).int)) }
        case .string_of_double: return { n, f in try .of(Ops.string_of_double(n.arg(0, f).num)) }
        case .string_of_string: return { n, f in try .of(Ops.string_of_string(f.work.text(n.arg(0, f).string))) }
        }
    }
}

final class HostNode: Node {
    let name: String
    let fn: JetFunction
    let args: [Node]
    private let params: [Conv]
    private let ret: Conv

    init(_ name: String, _ fn: JetFunction, _ args: [Node], params: [Conv], ret: Conv, _ type: String) {
        self.name = name
        self.fn = fn
        self.args = args
        self.params = params
        self.ret = ret
        super.init(type)
    }

    override func ev(_ f: Frame) throws -> Value {
        let given = try zip(args, params).map { arg, conv in try conv.write(try arg.ev(f), f.work) }
        let result: JetValue
        do {
            result = try fn.body(given)
        } catch let e as JetRuntimeError {
            throw e
        } catch {
            throw JetRuntimeError(Msg.function_failed(name, error), cause: error)
        }
        return try ret.read(result, "\(name)() result")
    }
}

// ------------------------------------------------------------------ operators

/// Operator implementations from langs/swift/Ops.swift.
enum Ops {
    // Swift implementations of every Jet operator and method.
    //
    // Each function tagged `// jet:op <id>` implements the overload with that id
    // in spec/jet.spec.json. The generator checks that every overload has exactly
    // one tagged function and calls it with the arguments in signature order:
    //
    //   bool -> Bool   int -> Int64   double -> Double (ints are converted first)
    //   string -> String   list<T> -> [Value]   json -> JetValue
    //   T (any element) -> Value
    //   lazy operand -> a closure returning the value
    //   fn<T, R> -> Fn, called with one element
    //   Work, for overloads that count work themselves ("work": "own")
    //
    // The result is any of these types too. A list<double> can hold ints (an int list
    // widened to double), so read its elements with x.num. Untagged helpers are fine.
    // The generator places this file inside `enum Ops`.
    //
    // Two things to keep in mind: Swift traps on integer overflow and on converting a
    // double that doesn't fit, which would crash the app, and it compares strings by
    // canonical equivalence and counts grapheme clusters. Use the ...ReportingOverflow
    // methods, and the UTF-8 or scalar views and the helpers in Support.swift.

    typealias Fn = (Value) throws -> Value

    // ---------------------------------------------------------------- helpers

    private static let maxExact: Int64 = (1 << 53) - 1  // ints are exact only up to 2^53 on every runtime (JS numbers are doubles)

    /// The result of a ...ReportingOverflow method, or an error.
    @inline(__always)
    private static func checked(_ r: (partialValue: Int64, overflow: Bool)) throws -> Int64 {
        if r.overflow { throw fail(Msg.integer_overflow()) }
        return r.partialValue
    }

    // ---------------------------------------------------------------- logic

    // jet:op logical_or
    static func logical_or(_ a: Bool, _ b: () throws -> Bool) rethrows -> Bool { try a || b() }
    // jet:op logical_and
    static func logical_and(_ a: Bool, _ b: () throws -> Bool) rethrows -> Bool { try a && b() }
    // jet:op logical_not
    static func logical_not(_ a: Bool) -> Bool { !a }

    // ---------------------------------------------------------------- equality and order

    // jet:op eq_bool
    static func eq_bool(_ a: Bool, _ b: Bool) -> Bool { a == b }
    // jet:op eq_int
    static func eq_int(_ a: Int64, _ b: Int64) -> Bool { a == b }
    // jet:op eq_double
    static func eq_double(_ a: Double, _ b: Double) -> Bool { a == b }
    // jet:op eq_string
    static func eq_string(_ a: String, _ b: String) -> Bool { sameString(a, b) }

    // jet:op ne_bool
    static func ne_bool(_ a: Bool, _ b: Bool) -> Bool { a != b }
    // jet:op ne_int
    static func ne_int(_ a: Int64, _ b: Int64) -> Bool { a != b }
    // jet:op ne_double
    static func ne_double(_ a: Double, _ b: Double) -> Bool { a != b }
    // jet:op ne_string
    static func ne_string(_ a: String, _ b: String) -> Bool { !sameString(a, b) }

    // jet:op lt_int
    static func lt_int(_ a: Int64, _ b: Int64) -> Bool { a < b }
    // jet:op lt_double
    static func lt_double(_ a: Double, _ b: Double) -> Bool { a < b }
    // jet:op lt_string
    static func lt_string(_ a: String, _ b: String) -> Bool { compareStrings(a, b) < 0 }

    // jet:op le_int
    static func le_int(_ a: Int64, _ b: Int64) -> Bool { a <= b }
    // jet:op le_double
    static func le_double(_ a: Double, _ b: Double) -> Bool { a <= b }
    // jet:op le_string
    static func le_string(_ a: String, _ b: String) -> Bool { compareStrings(a, b) <= 0 }

    // jet:op gt_int
    static func gt_int(_ a: Int64, _ b: Int64) -> Bool { a > b }
    // jet:op gt_double
    static func gt_double(_ a: Double, _ b: Double) -> Bool { a > b }
    // jet:op gt_string
    static func gt_string(_ a: String, _ b: String) -> Bool { compareStrings(a, b) > 0 }

    // jet:op ge_int
    static func ge_int(_ a: Int64, _ b: Int64) -> Bool { a >= b }
    // jet:op ge_double
    static func ge_double(_ a: Double, _ b: Double) -> Bool { a >= b }
    // jet:op ge_string
    static func ge_string(_ a: String, _ b: String) -> Bool { compareStrings(a, b) >= 0 }

    // jet:op in_bool
    static func in_bool(_ x: Bool, _ xs: [Value]) -> Bool { xs.contains { $0.bool == x } }
    // jet:op in_int
    static func in_int(_ x: Int64, _ xs: [Value]) -> Bool { xs.contains { $0.int == x } }
    // jet:op in_double
    static func in_double(_ x: Double, _ xs: [Value]) -> Bool { xs.contains { $0.num == x } }
    // jet:op in_string
    static func in_string(_ x: String, _ xs: [Value]) -> Bool { xs.contains { sameString($0.string, x) } }

    // ---------------------------------------------------------------- arithmetic

    // jet:op add_int
    static func add_int(_ a: Int64, _ b: Int64) throws -> Int64 { try checked(a.addingReportingOverflow(b)) }
    // jet:op add_double
    static func add_double(_ a: Double, _ b: Double) -> Double { a + b }
    // jet:op concat_string
    static func concat_string(_ a: String, _ b: String) -> String { a + b }
    // jet:op concat_list
    static func concat_list(_ a: [Value], _ b: [Value]) -> [Value] { a + b }

    // jet:op sub_int
    static func sub_int(_ a: Int64, _ b: Int64) throws -> Int64 { try checked(a.subtractingReportingOverflow(b)) }
    // jet:op sub_double
    static func sub_double(_ a: Double, _ b: Double) -> Double { a - b }

    // jet:op mul_int
    static func mul_int(_ a: Int64, _ b: Int64) throws -> Int64 { try checked(a.multipliedReportingOverflow(by: b)) }
    // jet:op mul_double
    static func mul_double(_ a: Double, _ b: Double) -> Double { a * b }

    // jet:op div_int
    static func div_int(_ a: Int64, _ b: Int64) throws -> Int64 {
        if b == 0 { throw fail(Msg.division_by_zero()) }
        return try checked(a.dividedReportingOverflow(by: b))  // truncates toward zero
    }
    // jet:op div_double
    static func div_double(_ a: Double, _ b: Double) -> Double { a / b }  // IEEE: x / 0 is +-inf, 0 / 0 is nan

    // jet:op mod_int
    static func mod_int(_ a: Int64, _ b: Int64) throws -> Int64 {
        if b == 0 { throw fail(Msg.modulo_by_zero()) }
        return b == -1 ? 0 : a % b  // sign follows a; Int64.min % -1 traps
    }
    // jet:op mod_double
    static func mod_double(_ a: Double, _ b: Double) -> Double { a.truncatingRemainder(dividingBy: b) }  // fmod

    // jet:op neg_int
    static func neg_int(_ a: Int64) throws -> Int64 { try sub_int(0, a) }
    // jet:op neg_double
    static func neg_double(_ a: Double) -> Double { -a }

    // ---------------------------------------------------------------- lists

    // jet:op index
    static func index(_ xs: [Value], _ i: Int64) throws -> Value {
        if i < 0 || i >= xs.count { throw fail(Msg.index_out_of_range(i, xs.count)) }
        return xs[Int(i)]
    }

    // jet:op size
    static func size(_ xs: [Value]) -> Int64 { Int64(xs.count) }

    // jet:op sum_int
    static func sum_int(_ xs: [Value]) throws -> Int64 {
        var s: Int64 = 0
        for x in xs { s = try add_int(s, x.int) }
        return s
    }

    // jet:op sum_double
    static func sum_double(_ xs: [Value]) -> Double {
        var s = 0.0
        for x in xs { s += x.num }  // plain left-to-right addition, like every other runtime
        return s
    }

    // jet:op map
    static func map(_ xs: [Value], _ f: Fn) throws -> [Value] { try xs.map(f) }
    // jet:op filter
    static func filter(_ xs: [Value], _ f: Fn) throws -> [Value] { try xs.filter { try f($0).bool } }
    // jet:op all
    static func all(_ xs: [Value], _ f: Fn) throws -> Bool { try xs.allSatisfy { try f($0).bool } }
    // jet:op any
    static func any(_ xs: [Value], _ f: Fn) throws -> Bool { try xs.contains { try f($0).bool } }

    // ---------------------------------------------------------------- list helpers

    private static func nonEmpty(_ xs: [Value], _ what: String) throws -> [Value] {
        if xs.isEmpty { throw fail(Msg.empty_list(what)) }
        return xs
    }

    private static func countOk(_ n: Int64, _ what: String) throws -> Int {
        if n < 0 { throw fail(Msg.negative_count(what, n)) }
        return Int(clamping: n)
    }

    /// Whether a sorts before b: numbers ascending with NaN last, strings by code point.
    private static func precedes(_ a: Value, _ b: Value) -> Bool {
        switch (a, b) {
        case (.int(let x), .int(let y)): return x < y
        case (.string(let x), .string(let y)): return compareStrings(x, y) < 0
        default:
            let x = a.num, y = b.num
            return x < y || (!x.isNaN && y.isNaN)
        }
    }

    /// xs in the order of their keys; equal keys keep their order (Swift doesn't promise that sort is stable).
    private static func sorted(_ xs: [Value], by keys: [Value]) -> [Value] {
        xs.indices.sorted { i, j in
            precedes(keys[i], keys[j]) || (i < j && !precedes(keys[j], keys[i]))
        }.map { xs[$0] }
    }

    /// Drops repeats, keeping the first of each.
    private static func unique<Key: Hashable>(_ xs: [Value], _ key: (Value) -> Key) -> [Value] {
        var seen = Set<Key>()
        return xs.filter { seen.insert(key($0)).inserted }
    }

    private static func extreme(_ xs: [Value], _ what: String, _ better: (Double, Double) -> Bool) throws -> Double {
        var m = try nonEmpty(xs, what)[0].num
        for o in xs {
            let x = o.num
            if x.isNaN { return .nan }
            if better(x, m) { m = x }
        }
        return m
    }

    // jet:op count
    static func count(_ xs: [Value], _ f: Fn) throws -> Int64 {
        var n: Int64 = 0
        for x in xs where try f(x).bool { n += 1 }
        return n
    }

    // jet:op first
    static func first(_ xs: [Value]) throws -> Value { try nonEmpty(xs, "first()")[0] }
    // jet:op last
    static func last(_ xs: [Value]) throws -> Value { try nonEmpty(xs, "last()")[xs.count - 1] }
    // jet:op reverse
    static func reverse(_ xs: [Value]) -> [Value] { xs.reversed() }
    // jet:op take
    static func take(_ xs: [Value], _ n: Int64) throws -> [Value] { Array(xs.prefix(try countOk(n, "take()"))) }
    // jet:op skip
    static func skip(_ xs: [Value], _ n: Int64) throws -> [Value] { Array(xs.dropFirst(try countOk(n, "skip()"))) }

    // jet:op sort_int
    static func sort_int(_ xs: [Value]) -> [Value] { xs.map(\.int).sorted().map { .int($0) } }
    // jet:op sort_double
    static func sort_double(_ xs: [Value]) -> [Value] { sorted(xs, by: xs) }
    // jet:op sort_string
    static func sort_string(_ xs: [Value]) -> [Value] { sorted(xs, by: xs) }
    // jet:op sort_by
    static func sort_by(_ xs: [Value], _ f: Fn, _ work: Work) throws -> [Value] {
        let keys = try xs.map { x in
            let key = try f(x)
            if case .string(let s) = key { try work.spend(Work.of(s)) }
            return key
        }
        // Ints among doubles compare as doubles, all of them: with some exact, there would be no one order.
        let doubles = keys.contains { if case .double = $0 { return true } else { return false } }
        return sorted(xs, by: doubles ? keys.map { .double($0.num) } : keys)
    }

    // jet:op distinct_bool
    static func distinct_bool(_ xs: [Value]) -> [Value] { unique(xs, \.bool) }
    // jet:op distinct_int
    static func distinct_int(_ xs: [Value]) -> [Value] { unique(xs, \.int) }
    // jet:op distinct_double
    static func distinct_double(_ xs: [Value]) -> [Value] {
        // All NaNs count as one value, as do 0.0 and -0.0.
        unique(xs) { x -> UInt64 in
            let d = x.num
            return d.isNaN ? Double.nan.bitPattern : d == 0 ? 0 : d.bitPattern
        }
    }
    // jet:op distinct_string
    static func distinct_string(_ xs: [Value]) -> [Value] { unique(xs) { ExactKey($0.string) } }

    // jet:op avg_int
    static func avg_int(_ xs: [Value]) throws -> Double { Double(try sum_int(nonEmpty(xs, "avg()"))) / Double(xs.count) }
    // jet:op avg_double
    static func avg_double(_ xs: [Value]) throws -> Double { sum_double(try nonEmpty(xs, "avg()")) / Double(xs.count) }

    // jet:op min_list_int
    static func min_list_int(_ xs: [Value]) throws -> Int64 { try nonEmpty(xs, "min()").reduce(.max) { min($0, $1.int) } }
    // jet:op min_list_double
    static func min_list_double(_ xs: [Value]) throws -> Double { try extreme(xs, "min()", <) }
    // jet:op max_list_int
    static func max_list_int(_ xs: [Value]) throws -> Int64 { try nonEmpty(xs, "max()").reduce(.min) { max($0, $1.int) } }
    // jet:op max_list_double
    static func max_list_double(_ xs: [Value]) throws -> Double { try extreme(xs, "max()", >) }

    // jet:op join
    static func join(_ xs: [Value], _ sep: String, _ work: Work) throws -> String {
        try work.spend(Int64(xs.count) * Work.of(sep))
        return xs.map(\.string).joined(separator: sep)
    }

    // ---------------------------------------------------------------- strings
    // Positions and lengths count Unicode code points (scalars), not Characters.

    private static func isSpace(_ c: UInt8) -> Bool { c == 0x20 || (0x09...0x0D).contains(c) }  // \t \n \v \f \r

    private static func mapBytes(_ s: String, _ f: (UInt8) -> UInt8) -> String { String(decoding: s.utf8.map(f), as: UTF8.self) }

    /// The offsets in s of every non-overlapping part, left to right, up to limit of them. part is not empty.
    private static func find(_ part: [UInt8], in s: [UInt8], limit: Int = .max) -> [Int] {
        var out: [Int] = []
        s.withUnsafeBufferPointer { s in
            part.withUnsafeBufferPointer { part in
                var i = 0
                while i + part.count <= s.count && out.count < limit {
                    if s[i] == part[0] && memcmp(s.baseAddress! + i, part.baseAddress!, part.count) == 0 {
                        out.append(i)
                        i += part.count
                    } else {
                        i += 1
                    }
                }
            }
        }
        return out
    }

    /// The pieces of s between each sep, which is not empty.
    private static func pieces(_ s: String, _ sep: String) -> [String] {
        let bytes = Array(s.utf8), part = Array(sep.utf8)
        var start = 0
        var out: [String] = []
        for i in find(part, in: bytes) + [bytes.count] {
            out.append(String(decoding: bytes[start..<i], as: UTF8.self))
            start = i + part.count
        }
        return out
    }

    // jet:op length
    static func length(_ s: String) -> Int64 { Int64(s.unicodeScalars.count) }
    // jet:op upper
    static func upper(_ s: String) -> String { mapBytes(s) { (0x61...0x7A).contains($0) ? $0 - 32 : $0 } }  // ASCII only, like every runtime
    // jet:op lower
    static func lower(_ s: String) -> String { mapBytes(s) { (0x41...0x5A).contains($0) ? $0 + 32 : $0 } }
    // jet:op trim
    static func trim(_ s: String) -> String {
        let bytes = s.utf8
        guard let start = bytes.firstIndex(where: { !isSpace($0) }), let end = bytes.lastIndex(where: { !isSpace($0) }) else { return "" }
        return String(decoding: bytes[start...end], as: UTF8.self)
    }
    /// Counts looking for a text in s, on top of reading both.
    private static func search(_ s: String, _ part: String, _ work: Work) throws { try work.spend(Work.of(s) * Work.of(part)) }

    // jet:op contains
    static func contains(_ s: String, _ part: String, _ work: Work) throws -> Bool { try index_of(s, part, work) >= 0 }
    // jet:op starts_with
    static func starts_with(_ s: String, _ prefix: String) -> Bool { s.utf8.starts(with: prefix.utf8) }
    // jet:op ends_with
    static func ends_with(_ s: String, _ suffix: String) -> Bool { s.utf8.suffix(suffix.utf8.count).elementsEqual(suffix.utf8) }
    // jet:op index_of
    static func index_of(_ s: String, _ part: String, _ work: Work) throws -> Int64 {
        try search(s, part, work)
        if part.isEmpty { return 0 }
        let bytes = Array(s.utf8)
        guard let i = find(Array(part.utf8), in: bytes, limit: 1).first else { return -1 }
        return bytes[..<i].reduce(0) { $0 + ($1 & 0xC0 == 0x80 ? 0 : 1) }  // count the bytes that start a code point
    }

    // jet:op substring_from
    static func substring_from(_ s: String, _ start: Int64) throws -> String { try substring(s, start, length(s)) }

    // jet:op substring
    static func substring(_ s: String, _ start: Int64, _ end: Int64) throws -> String {
        let n = length(s)
        if start < 0 || end > n || start > end { throw fail(Msg.substring_range(start, end, n)) }
        let scalars = s.unicodeScalars
        let from = scalars.index(scalars.startIndex, offsetBy: Int(start))
        return String(scalars[from..<scalars.index(from, offsetBy: Int(end - start))])
    }

    // jet:op replace
    static func replace(_ s: String, _ from: String, _ to: String, _ work: Work) throws -> String {
        if from.isEmpty { throw fail(Msg.empty_search()) }
        try search(s, from, work)
        let parts = pieces(s, from)
        try work.spend(Int64(parts.count - 1) * (1 + Work.of(to)))
        return parts.joined(separator: to)
    }

    // jet:op split
    static func split(_ s: String, _ sep: String, _ work: Work) throws -> [Value] {
        try search(s, sep, work)
        return try work.items(sep.isEmpty ? s.unicodeScalars.map { .string(String($0)) } : pieces(s, sep).map { .string($0) })
    }

    // ---------------------------------------------------------------- dates
    // Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
    // calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

    private static let dayLength: Int64 = 86400
    private static let minTime: Int64 = -62167219200  // 0000-01-01T00:00:00Z
    private static let maxTime: Int64 = 253402300799  // 9999-12-31T23:59:59Z

    private static func floorMod(_ a: Int64, _ b: Int64) -> Int64 {
        let r = a % b
        return r < 0 ? r + b : r
    }
    private static func floorDiv(_ a: Int64, _ b: Int64) -> Int64 { a / b - (a % b < 0 ? 1 : 0) }
    private static func isLeap(_ y: Int64) -> Bool { y % 4 == 0 && (y % 100 != 0 || y % 400 == 0) }
    private static func monthDays(_ y: Int64, _ m: Int64) -> Int64 {
        switch m {
        case 2: return isLeap(y) ? 29 : 28
        case 4, 6, 9, 11: return 30
        default: return 31
        }
    }

    private static func daysFromCivil(_ year: Int64, _ m: Int64, _ d: Int64) -> Int64 {
        let y = m <= 2 ? year - 1 : year
        let era = floorDiv(y, 400)
        let yoe = y - era * 400
        let doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1
        let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy
        return era * 146097 + doe - 719468
    }

    private static func civil(_ t: Int64, _ what: String) throws -> (y: Int64, m: Int64, d: Int64) {
        if t < minTime || t > maxTime { throw fail(Msg.time_range(what, t)) }
        let z = floorDiv(t, dayLength) + 719468
        let era = floorDiv(z, 146097)
        let doe = z - era * 146097
        let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365
        let doy = doe - (365 * yoe + yoe / 4 - yoe / 100)
        let mp = (5 * doy + 2) / 153
        let m = mp < 10 ? mp + 3 : mp - 9
        return (yoe + era * 400 + (m <= 2 ? 1 : 0), m, doy - (153 * mp + 2) / 5 + 1)
    }

    private static func pad(_ n: Int64, _ width: Int) -> String {
        let s = String(n)
        return String(repeating: "0", count: max(0, width - s.utf8.count)) + s
    }

    /// Reads "YYYY-MM-DD", then optionally "Thh:mm" (or a space for the T), ":ss" with a fraction, and "Z" or "+hh:mm".
    private static func isoTime(_ s: String) -> Int64? {
        var rest = Array(s.utf8)[...]
        func skip(_ c: Character) -> Bool {
            if rest.first != c.asciiValue { return false }
            rest.removeFirst()
            return true
        }
        func digits(_ count: Int) -> Int64? {
            let part = rest.prefix(count)
            if part.count < count || !part.allSatisfy({ (0x30...0x39).contains($0) }) { return nil }
            rest = rest.dropFirst(count)
            return part.reduce(0) { $0 * 10 + Int64($1 - 0x30) }
        }
        func hoursAndMinutes() -> Int64? {
            guard let h = digits(2), skip(":"), let m = digits(2), h <= 23, m <= 59 else { return nil }
            return h * 3600 + m * 60
        }
        guard let y = digits(4), skip("-"), let m = digits(2), skip("-"), let d = digits(2),
              (1...12).contains(m), d >= 1, d <= monthDays(y, m) else { return nil }
        var t = daysFromCivil(y, m, d) * dayLength
        if rest.isEmpty { return t }
        guard skip("T") || skip(" "), let clock = hoursAndMinutes() else { return nil }
        t += clock
        if skip(":") {
            guard let sec = digits(2), sec <= 59 else { return nil }
            t += sec
            if skip(".") {
                guard digits(1) != nil else { return nil }
                while digits(1) != nil {}
            }
        }
        if rest.isEmpty || skip("Z") { return rest.isEmpty ? t : nil }
        let ahead = skip("+")
        guard ahead || skip("-"), let offset = hoursAndMinutes(), rest.isEmpty else { return nil }
        return ahead ? t - offset : t + offset
    }

    // jet:op time_of_string
    static func time_of_string(_ s: String) throws -> Int64 {
        guard let t = isoTime(s) else {
            throw fail(Msg.invalid_time(s))
        }
        return t
    }

    // jet:op date_of_time
    static func date_of_time(_ t: Int64) throws -> String {
        let c = try civil(t, "date()")
        return "\(pad(c.y, 4))-\(pad(c.m, 2))-\(pad(c.d, 2))"
    }

    // jet:op datetime_of_time
    static func datetime_of_time(_ t: Int64) throws -> String {
        try "\(date_of_time(t))T\(pad(hour(t), 2)):\(pad(minute(t), 2)):\(pad(second(t), 2))Z"
    }

    // jet:op year
    static func year(_ t: Int64) throws -> Int64 { try civil(t, "year()").y }
    // jet:op month
    static func month(_ t: Int64) throws -> Int64 { try civil(t, "month()").m }
    // jet:op day
    static func day(_ t: Int64) throws -> Int64 { try civil(t, "day()").d }
    // jet:op hour
    static func hour(_ t: Int64) -> Int64 { floorMod(t, dayLength) / 3600 }
    // jet:op minute
    static func minute(_ t: Int64) -> Int64 { floorMod(t, 3600) / 60 }
    // jet:op second
    static func second(_ t: Int64) -> Int64 { floorMod(t, 60) }
    // jet:op weekday
    static func weekday(_ t: Int64) -> Int64 { floorMod(floorDiv(t, dayLength) + 3, 7) + 1 }  // 1970-01-01 was a Thursday
    // jet:op add_days
    static func add_days(_ t: Int64, _ n: Int64) throws -> Int64 { try add_int(t, mul_int(n, dayLength)) }

    // jet:op add_months
    static func add_months(_ t: Int64, _ n: Int64) throws -> Int64 {
        let c = try civil(t, "add_months()")
        // Beyond 10000 years either way the result is out of range; checking first avoids an overflow below.
        let total = (-120000...120000).contains(n) ? c.y * 12 + (c.m - 1) + n : -1
        let y = floorDiv(total, 12)
        let m = floorMod(total, 12) + 1
        if y < 0 || y > 9999 { throw fail(Msg.add_months_range()) }
        return daysFromCivil(y, m, min(c.d, monthDays(y, m))) * dayLength + floorMod(t, dayLength)
    }

    // jet:op days_between
    static func days_between(_ a: Int64, _ b: Int64) -> Int64 { floorDiv(b, dayLength) - floorDiv(a, dayLength) }

    // ---------------------------------------------------------------- json

    private static func kind(_ j: JetValue) -> String {
        switch j {
        case .null: return "null"
        case .bool: return "boolean"
        case .int, .double: return "number"
        case .string: return "string"
        case .list: return "array"
        case .object: return "object"
        }
    }

    // jet:op json_at
    static func json_at(_ j: JetValue, _ i: Int64) throws -> JetValue {
        if case .null = j { throw Missing(message: Msg.json_index_null(i)) }
        guard case .list(let xs) = j else { throw fail(Msg.json_index_type(i, kind(j))) }
        if i < 0 || i >= xs.count { throw Missing(message: Msg.index_out_of_range(i, xs.count)) }
        return xs[Int(i)]
    }

    // jet:op json_key
    static func json_key(_ j: JetValue, _ k: String) throws -> JetValue {
        if case .null = j { throw Missing(message: Msg.json_member_null(k)) }
        guard case .object(let o) = j else { throw fail(Msg.json_member_type(k, kind(j))) }
        guard let v = o[k] else { throw Missing(message: Msg.json_no_key(k)) }
        return v
    }

    // jet:op size_json
    static func size_json(_ j: JetValue) throws -> Int64 {
        switch j {
        case .list(let xs): return Int64(xs.count)
        case .object(let o): return Int64(o.count)
        default: throw fail(Msg.json_size_type(kind(j)))
        }
    }

    // jet:op json_get
    static func json_get(_ j: JetValue, _ k: String) throws -> JetValue {
        guard case .object(let o) = j else { throw fail(Msg.json_get_type(k, kind(j))) }
        return o[k] ?? .null
    }

    // jet:op json_has
    static func json_has(_ j: JetValue, _ k: String) -> Bool { j[k] != nil }

    // jet:op json_keys
    static func json_keys(_ j: JetValue, _ work: Work) throws -> [Value] {
        guard case .object(let o) = j else { throw fail(Msg.json_keys_type(kind(j))) }
        return try work.texts(o.keys.sorted { compareStrings($0, $1) < 0 }.map { .string($0) })
    }

    // jet:op json_is_null
    static func json_is_null(_ j: JetValue) -> Bool {
        if case .null = j { return true }
        return false
    }

    // jet:op json_as_bool
    static func json_as_bool(_ j: JetValue) throws -> Bool {
        guard case .bool(let b) = j else { throw fail(Msg.json_conversion("as_bool", kind(j))) }
        return b
    }

    // jet:op json_as_int
    static func json_as_int(_ j: JetValue) throws -> Int64 {
        switch j {
        case .int(let i): return i
        case .double(let d) where isWholeInt(d): return Int64(d)  // whole numbers such as 3.0
        case .double(let d): throw fail(Msg.json_conversion("as_int", numberText(d)))
        default: throw fail(Msg.json_conversion("as_int", kind(j)))
        }
    }

    // jet:op json_as_double
    static func json_as_double(_ j: JetValue) throws -> Double {
        guard let d = j.doubleValue else { throw fail(Msg.json_conversion("as_double", kind(j))) }
        return d
    }

    // jet:op json_as_string
    static func json_as_string(_ j: JetValue, _ work: Work) throws -> String {
        guard case .string(let s) = j else { throw fail(Msg.json_conversion("as_string", kind(j))) }
        return try work.text(s)
    }

    // jet:op json_as_list
    static func json_as_list(_ j: JetValue, _ work: Work) throws -> [Value] {
        guard case .list(let xs) = j else { throw fail(Msg.json_conversion("as_list", kind(j))) }
        try work.spend(Int64(xs.count))
        return xs.map { .json($0) }
    }

    // ---------------------------------------------------------------- ?? (fallback)

    /// The left json value, or nil if it is null or missing (Missing from a json access).
    private static func present(_ left: () throws -> JetValue) throws -> JetValue? {
        do {
            let j = try left()
            return json_is_null(j) ? nil : j
        } catch is Missing {
            return nil
        }
    }

    // jet:op coalesce_json
    static func coalesce_json(_ left: () throws -> JetValue, _ right: () throws -> JetValue) throws -> JetValue { try present(left) ?? right() }
    // jet:op coalesce_bool
    static func coalesce_bool(_ left: () throws -> JetValue, _ right: () throws -> Bool) throws -> Bool { try present(left).map(json_as_bool) ?? right() }
    // jet:op coalesce_int
    static func coalesce_int(_ left: () throws -> JetValue, _ right: () throws -> Int64) throws -> Int64 { try present(left).map(json_as_int) ?? right() }
    // jet:op coalesce_double
    static func coalesce_double(_ left: () throws -> JetValue, _ right: () throws -> Double) throws -> Double { try present(left).map(json_as_double) ?? right() }
    // jet:op coalesce_string
    static func coalesce_string(_ left: () throws -> JetValue, _ right: () throws -> String, _ work: Work) throws -> String {
        if let j = try present(left) { return try json_as_string(j, work) }
        return try work.text(right())
    }

    // ---------------------------------------------------------------- math

    /// A double that must become an int: finite and within the exact int range.
    private static func toInt(_ d: Double, _ what: String) throws -> Int64 {
        if !d.isFinite || abs(d) > Double(maxExact) { throw fail(Msg.int_range(what, numberText(d))) }
        return Int64(d)
    }

    /// Rounds half away from zero: round(2.5) = 3, round(-2.5) = -3.
    private static func roundHalfAway(_ x: Double) -> Double { x.rounded(.toNearestOrAwayFromZero) }

    private static func min2(_ a: Double, _ b: Double) -> Double { a.isNaN || b.isNaN ? .nan : b < a ? b : a }
    private static func max2(_ a: Double, _ b: Double) -> Double { a.isNaN || b.isNaN ? .nan : b > a ? b : a }

    // jet:op abs_int
    static func abs_int(_ a: Int64) throws -> Int64 { a < 0 ? try neg_int(a) : a }
    // jet:op abs_double
    static func abs_double(_ a: Double) -> Double { abs(a) }

    // jet:op min_int
    static func min_int(_ a: Int64, _ b: Int64) -> Int64 { min(a, b) }
    // jet:op min_double
    static func min_double(_ a: Double, _ b: Double) -> Double { min2(a, b) }
    // jet:op max_int
    static func max_int(_ a: Int64, _ b: Int64) -> Int64 { max(a, b) }
    // jet:op max_double
    static func max_double(_ a: Double, _ b: Double) -> Double { max2(a, b) }

    // jet:op clamp_int
    static func clamp_int(_ x: Int64, _ lo: Int64, _ hi: Int64) throws -> Int64 {
        if lo > hi { throw fail(Msg.clamp_range(lo, hi)) }
        return min(max(x, lo), hi)
    }

    // jet:op clamp_double
    static func clamp_double(_ x: Double, _ lo: Double, _ hi: Double) throws -> Double {
        if lo > hi { throw fail(Msg.clamp_range(numberText(lo), numberText(hi))) }
        return min2(max2(x, lo), hi)
    }

    // jet:op floor_to_int
    static func floor_to_int(_ x: Double) throws -> Int64 { try toInt(x.rounded(.down), "floor") }
    // jet:op ceil_to_int
    static func ceil_to_int(_ x: Double) throws -> Int64 { try toInt(x.rounded(.up), "ceil") }
    // jet:op round_to_int
    static func round_to_int(_ x: Double) throws -> Int64 { try toInt(roundHalfAway(x), "round") }

    private static let powersOfTen: [Double] = [1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15]

    // jet:op round_digits
    static func round_digits(_ x: Double, _ n: Int64) throws -> Double {
        if n < -15 || n > 15 { throw fail(Msg.round_places(n)) }
        let f = powersOfTen[Int(abs(n))]
        let r = n >= 0 ? roundHalfAway(x * f) / f : roundHalfAway(x / f) * f
        return r == 0 ? 0 : r
    }

    // jet:op pow_int
    static func pow_int(_ a: Int64, _ b: Int64) throws -> Int64 {
        if b < 0 { throw fail(Msg.pow_exponent(b, a)) }
        var r: Int64 = 1
        var square = a
        var e = b
        while e > 0 {
            if e % 2 == 1 { r = try mul_int(r, square) }
            if e > 1 { square = try mul_int(square, square) }
            e /= 2
        }
        return r
    }

    // jet:op pow_double
    static func pow_double(_ a: Double, _ b: Double) -> Double {
        // As in JavaScript: a nan exponent, or 1 to an infinite power, is nan (C's pow gives 1).
        b.isNaN || (abs(a) == 1 && b.isInfinite) ? .nan : pow(a, b)
    }

    // jet:op sqrt_double
    static func sqrt_double(_ a: Double) throws -> Double {
        if a < 0 { throw fail(Msg.sqrt_negative(numberText(a))) }
        return a.squareRoot()
    }

    // ---------------------------------------------------------------- conversions

    /// Whether s is a number as double() takes it: "3.5", "-1e3", ".5", "2."; Double(s) also takes "0x1p3" and "nan".
    private static func isNumber(_ s: String) -> Bool {
        var rest = s.utf8[...]
        func skip(_ chars: String) -> Bool {
            guard let c = rest.first, chars.utf8.contains(c) else { return false }
            rest = rest.dropFirst()
            return true
        }
        func digits() -> Bool {
            let n = rest.count
            rest = rest.drop { (0x30...0x39).contains($0) }
            return rest.count < n
        }
        _ = skip("+-")
        let whole = digits()
        let fraction = skip(".") && digits()
        if !whole && !fraction { return false }
        if skip("eE") {
            _ = skip("+-")
            if !digits() { return false }
        }
        return rest.isEmpty
    }

    // jet:op int_of_int
    static func int_of_int(_ a: Int64) -> Int64 { a }
    // jet:op int_of_double
    static func int_of_double(_ d: Double) throws -> Int64 { try toInt(d.rounded(.towardZero), "int") }

    // jet:op int_of_string
    static func int_of_string(_ s: String) throws -> Int64 {
        let digits = s.utf8.first == UInt8(ascii: "-") || s.utf8.first == UInt8(ascii: "+") ? s.utf8.dropFirst() : s.utf8[...]
        if digits.isEmpty || !digits.allSatisfy({ (0x30...0x39).contains($0) }) { throw fail(Msg.not_an_integer(s)) }
        guard let v = Int64(s), (-maxExact...maxExact).contains(v) else { throw fail(Msg.integer_text_range(s)) }
        return v
    }

    // jet:op double_of_double
    static func double_of_double(_ d: Double) -> Double { d }

    // jet:op double_of_string
    static func double_of_string(_ s: String) throws -> Double {
        guard isNumber(s), let v = Double(s) else { throw fail(Msg.not_a_number(s)) }
        if !v.isFinite { throw fail(Msg.number_text_range(s)) }
        return v
    }

    // jet:op string_of_bool
    static func string_of_bool(_ b: Bool) -> String { b ? "true" : "false" }
    // jet:op string_of_int
    static func string_of_int(_ i: Int64) -> String { String(i) }

    // jet:op string_of_double
    static func string_of_double(_ d: Double) throws -> String {
        if !d.isFinite { throw fail(Msg.string_not_finite(numberText(d))) }
        return numberText(d)
    }

    // jet:op string_of_string
    static func string_of_string(_ s: String) -> String { s }
}

// ------------------------------------------------------------------ values in and out

/// A value from the app that doesn't fit; the path to it is put together on the way out.
struct BadValue: Error {
    let problem: String
    var path = ""
}

/// Runs f; a problem in it is inside `step`, such as "[2]" or ".price".
@inline(__always)
private func within<T>(_ step: @autoclosure () -> String, _ f: () throws -> T) throws -> T {
    do {
        return try f()
    } catch var e as BadValue {
        e.path = step() + e.path
        throw e
    }
}

/// Turns values of one type from the app into the evaluator's values and back, worked out once at load time.
/// Converters refer to each other, so a record can contain a list of itself.
final class Conv {
    private enum Kind { case bool, int, double, string, json, list, record }

    private let type: String
    private var kind = Kind.json
    private var element: Conv!
    private var shape: JetObject.Shape!
    private var fields: [Conv] = []
    /// Whether values of this type have no work to count when they leave the rule: no list, text or json.
    private var countless = false

    private init(_ type: String) { self.type = type }

    /// The value as the evaluator wants it; `root` names it in error messages.
    func read(_ v: JetValue, _ root: String) throws -> Value {
        do {
            return try read(v, 1)
        } catch let e as BadValue {
            throw fail("\(root)\(e.path): \(e.problem)")
        }
    }

    private func read(_ v: JetValue, _ depth: Int) throws -> Value {
        switch (kind, v) {
        case (.bool, .bool(let b)): return .bool(b)
        case (.string, .string(let s)): return .string(Conv.native(s))
        case (.double, .double(let d)): return .double(d)
        case (.double, .int(let i)): return .double(Double(i))
        case (.int, .int(let i)): return .int(i)
        case (.int, .double(let d)) where isWholeInt(d): return .int(Int64(d))
        case (.json, _): return .json(v)
        case (.list, .list(let xs)):
            try limit(depth)
            let el = element!
            var out: [Value] = []
            out.reserveCapacity(xs.count)
            for x in xs { out.append(try within("[\(out.count)]") { try el.read(x, depth + 1) }) }
            return .list(out)
        case (.record, .object(let o)):
            try limit(depth)
            var out: [Value] = []
            out.reserveCapacity(fields.count)
            for (i, name) in shape.keys.enumerated() {
                guard let x = o.member(name, near: i) else { throw BadValue(problem: Msg.missing_field(name)) }
                out.append(try within(".\(name)") { try fields[i].read(x, depth + 1) })
            }
            return .record(out)
        default:
            if kind == .list || kind == .record { try limit(depth) }
            throw BadValue(problem: Msg.expected_value(kind == .list ? "list" : type))
        }
    }

    /// Strings from Objective-C are UTF-16 behind the scenes, and slow to read as UTF-8 every time.
    @inline(__always)
    private static func native(_ s: String) -> String {
        if s.isContiguousUTF8 { return s }
        var s = s
        s.makeContiguousUTF8()
        return s
    }

    // Records can contain lists of themselves, so data can nest without end; cap it like rules.
    private func limit(_ depth: Int) throws {
        if depth > Lang.maxDepth { throw BadValue(problem: Msg.value_too_deep(Lang.maxDepth)) }
    }

    private func count(_ v: Value, _ work: Work) throws {
        if countless { return }
        switch kind {
        case .string: _ = try work.text(v.string)
        case .list:
            let xs = try work.items(v.list)
            if !element.countless { for x in xs { try element.count(x, work) } }
        case .record: for (field, x) in zip(fields, v.fields) { try field.count(x, work) }
        default: try Conv.countJSON(v.json, work)
        }
    }

    private static func countJSON(_ j: JetValue, _ work: Work) throws {
        switch j {
        case .string(let s): _ = try work.text(s)
        case .list(let xs):
            try work.spend(Int64(xs.count))
            for x in xs { try countJSON(x, work) }
        case .object(let o):
            try work.spend(Int64(o.count))
            for (key, x) in o {
                _ = try work.text(key)
                try countJSON(x, work)
            }
        default: break
        }
    }

    /// A value that leaves the rule, an output or an argument of a host function, as the app gets it: records
    /// as objects, and ints in double places as doubles.
    func write(_ v: Value, _ work: Work) throws -> JetValue {
        try count(v, work)  // first, as the rule may say to write more than fits in memory
        return write(v)
    }

    private func write(_ v: Value) -> JetValue {
        switch kind {
        case .bool: return .bool(v.bool)
        case .int: return .int(v.int)
        case .double: return .double(v.num)
        case .string: return .string(v.string)
        case .list: return .list(v.list.map { element.write($0) })
        case .record: return .object(JetObject(shape: shape, values: zip(fields, v.fields).map { $0.write($1) }))
        case .json: return v.json
        }
    }

    /// Makes the converters of one program, which work for as long as this exists.
    final class Factory {
        private let records: [String: [Field]]
        private var cache: [String: Conv] = [:]

        init(_ records: [String: [Field]]) { self.records = records }

        deinit {
            // Two that refer to each other would never be freed.
            for c in cache.values {
                c.element = nil
                c.fields = []
            }
        }

        func of(_ t: String) -> Conv {
            if let c = cache[t] { return c }
            let c = Conv(t)
            cache[t] = c  // before filling it in, so a record that contains itself finds itself
            switch t {
            case "bool": c.kind = .bool
            case "int": c.kind = .int
            case "double": c.kind = .double
            case "string": c.kind = .string
            case "json", "?": c.kind = .json  // "?": the items of an empty list, so there are none
            default:
                if Lang.isList(t) {
                    c.kind = .list
                    c.element = of(Lang.element(t))
                } else {
                    let fields = records[t]!
                    c.kind = .record
                    c.shape = JetObject.Shape(fields.map(\.name))
                    c.fields = fields.map { of($0.type) }
                }
            }
            c.countless = c.kind == .bool || c.kind == .int || c.kind == .double || c.kind == .record && c.fields.allSatisfy(\.countless)
            return c
        }
    }
}

// ------------------------------------------------------------------ JSON text

struct BadJSON: Error {
    let message: String
}

/// A strict JSON parser (RFC 8259). A repeated key keeps the last value, as in JavaScript.
struct JSONReader {
    /// JSON nests at most this deep.
    private static let maxDepth = 512

    /// A list or object that is still being read.
    private struct Open {
        var keys: [String]?  // nil for a list
        var values: [JetValue] = []
        func close() -> JetValue {
            guard let keys else { return .list(values) }
            return .object(JetObject(keys: keys, values: values))
        }
    }

    private let s: UnsafeBufferPointer<UInt8>
    private var i = 0

    static func read(_ text: String) throws -> JetValue {
        var text = text
        return try text.withUTF8 { bytes in
            var reader = JSONReader(s: bytes)
            return try reader.read()
        }
    }

    private init(s: UnsafeBufferPointer<UInt8>) { self.s = s }

    /// Reads a whole document, with its own stack: recursing 512 levels could exhaust a small thread's.
    private mutating func read() throws -> JetValue {
        var open: [Open] = []
        while true {
            var value = try begin(&open)
            // Add what is finished to what it is in, until something needs another value.
            while let done = value {
                guard !open.isEmpty else {
                    if i < s.count { throw bad("unexpected \(here) after the end") }
                    return done
                }
                open[open.count - 1].values.append(done)
                let isObject = open[open.count - 1].keys != nil
                if try more(isObject ? "}" : "]") {
                    if isObject { open[open.count - 1].keys!.append(try key()) }
                    value = nil
                } else {
                    value = open.removeLast().close()
                }
            }
        }
    }

    /// Reads a plain value or an empty list or object; or opens a list or object, up to its first value, and returns nil.
    private mutating func begin(_ open: inout [Open]) throws -> JetValue? {
        space()
        switch peek {
        case UInt8(ascii: "{"), UInt8(ascii: "["):
            if open.count >= JSONReader.maxDepth { throw bad(Msg.value_too_deep(JSONReader.maxDepth)) }
            let isObject = peek == UInt8(ascii: "{")
            i += 1
            space()
            if peek == (isObject ? UInt8(ascii: "}") : UInt8(ascii: "]")) {
                i += 1
                space()
                return isObject ? .object(JetObject()) : .list([])
            }
            open.append(Open(keys: isObject ? [try key()] : nil))
            return nil
        case UInt8(ascii: "\""): return .string(try string())
        case UInt8(ascii: "t"): return try word("true", .bool(true))
        case UInt8(ascii: "f"): return try word("false", .bool(false))
        case UInt8(ascii: "n"): return try word("null", .null)
        case UInt8(ascii: "-"), UInt8(ascii: "0")...UInt8(ascii: "9"): return try number()
        default: throw bad("unexpected \(here)")
        }
    }

    /// The byte here, or 0 at the end.
    private var peek: UInt8 { i < s.count ? s[i] : 0 }

    private var here: String {
        if i >= s.count { return "end of text" }
        // i is always at the start of a character.
        let scalar = String(decoding: UnsafeBufferPointer(rebasing: s[i..<min(i + 4, s.count)]), as: UTF8.self).unicodeScalars.first!
        return "'\(scalar)'"
    }

    private func bad(_ message: String) -> BadJSON { BadJSON(message: "\(message) at offset \(i)") }

    private mutating func space() {
        while i < s.count, s[i] == 0x20 || s[i] == 0x0A || s[i] == 0x0D || s[i] == 0x09 { i += 1 }
    }

    private mutating func word(_ text: String, _ value: JetValue) throws -> JetValue {
        guard s[i...].starts(with: text.utf8) else { throw bad("unexpected \(here)") }
        i += text.utf8.count
        space()
        return value
    }

    /// After an item: true if a comma follows, false if the list or object ends.
    private mutating func more(_ close: Character) throws -> Bool {
        let c = peek
        if c != UInt8(ascii: ",") && c != close.asciiValue { throw bad("expected ',' or '\(close)' but found \(here)") }
        i += 1
        space()
        return c == UInt8(ascii: ",")
    }

    /// A member's key and the colon.
    private mutating func key() throws -> String {
        if peek != UInt8(ascii: "\"") { throw bad("expected a string key but found \(here)") }
        let key = try string()
        if peek != UInt8(ascii: ":") { throw bad("expected ':' but found \(here)") }
        i += 1
        return key
    }

    private mutating func digits() throws {
        func isDigit() -> Bool { (0x30...0x39).contains(peek) }
        if !isDigit() { throw bad("expected a digit but found \(here)") }
        while isDigit() { i += 1 }
    }

    private mutating func number() throws -> JetValue {
        let start = i
        if peek == UInt8(ascii: "-") { i += 1 }
        if peek == UInt8(ascii: "0") { i += 1 } else { try digits() }
        var whole = true
        if peek == UInt8(ascii: ".") {
            whole = false
            i += 1
            try digits()
        }
        if peek == UInt8(ascii: "e") || peek == UInt8(ascii: "E") {
            whole = false
            i += 1
            if peek == UInt8(ascii: "+") || peek == UInt8(ascii: "-") { i += 1 }
            try digits()
        }
        let text = String(decoding: UnsafeBufferPointer(rebasing: s[start..<i]), as: UTF8.self)
        space()
        if whole, let n = Int64(text) { return .int(n) }
        return .double(Double(text)!)
    }

    private mutating func string() throws -> String {
        i += 1
        var start = i
        var out: [UInt8] = []
        while true {
            guard i < s.count else { throw bad(Msg.unterminated_string().text) }
            switch s[i] {
            case UInt8(ascii: "\""):
                let rest = UnsafeBufferPointer(rebasing: s[start..<i])
                i += 1
                space()
                if out.isEmpty { return String(decoding: rest, as: UTF8.self) }  // no escapes: the common case
                out.append(contentsOf: rest)
                return String(decoding: out, as: UTF8.self)
            case UInt8(ascii: "\\"):
                out.append(contentsOf: s[start..<i])
                out.append(contentsOf: String(try escape()).utf8)
                start = i
            case 0..<0x20: throw bad("control character in a string")
            default: i += 1
            }
        }
    }

    private mutating func escape() throws -> Unicode.Scalar {
        i += 1
        let c = peek
        i += 1
        switch c {
        case UInt8(ascii: "\""), UInt8(ascii: "\\"), UInt8(ascii: "/"): return Unicode.Scalar(c)
        case UInt8(ascii: "b"): return "\u{8}"
        case UInt8(ascii: "f"): return "\u{C}"
        case UInt8(ascii: "n"): return "\n"
        case UInt8(ascii: "r"): return "\r"
        case UInt8(ascii: "t"): return "\t"
        case UInt8(ascii: "u"):
            var v = try hex()
            if (0xD800...0xDBFF).contains(v), peek == UInt8(ascii: "\\") {
                i += 1
                guard peek == UInt8(ascii: "u") else { throw bad("invalid \\u escape") }
                i += 1
                let low = try hex()
                guard (0xDC00...0xDFFF).contains(low) else { throw bad("invalid \\u escape") }
                v = 0x10000 + (v - 0xD800) << 10 + (low - 0xDC00)
            }
            // Half a surrogate pair is not a character; the C++, Rust and .NET runtimes reject it too.
            guard let scalar = Unicode.Scalar(v) else { throw bad("invalid \\u escape") }
            return scalar
        default:
            i = min(i - 1, s.count)
            throw bad("invalid escape")
        }
    }

    private mutating func hex() throws -> UInt32 {
        var v: UInt32 = 0
        for _ in 0..<4 {
            guard let d = Lang.hexDigit(Unicode.Scalar(peek)) else { throw bad("invalid \\u escape") }
            v = v * 16 + d
            i += 1
        }
        return v
    }
}

enum JSONWriter {
    /// Writes v with its own stack, as the reader does.
    static func write(_ v: JetValue, to out: inout [UInt8]) {
        /// A list or object that is being written: its values left, and its keys if it has any.
        var open: [(values: ArraySlice<JetValue>, keys: [String]?)] = []
        begin(v, &open, &out)
        while let (values, keys) = open.last {
            guard let next = values.first else {
                out.append(keys == nil ? UInt8(ascii: "]") : UInt8(ascii: "}"))
                open.removeLast()
                continue
            }
            if values.startIndex > 0 { out.append(UInt8(ascii: ",")) }
            if let keys {
                quote(keys[values.startIndex], &out)
                out.append(UInt8(ascii: ":"))
            }
            open[open.count - 1].values.removeFirst()
            begin(next, &open, &out)
        }
    }

    private static func begin(_ v: JetValue, _ open: inout [(values: ArraySlice<JetValue>, keys: [String]?)], _ out: inout [UInt8]) {
        switch v {
        case .null: out.append(contentsOf: "null".utf8)
        case .bool(let b): out.append(contentsOf: (b ? "true" : "false").utf8)
        case .int(let i): out.append(contentsOf: String(i).utf8)
        case .double(let d): out.append(contentsOf: (d.isFinite ? d.description : "null").utf8)
        case .string(let s): quote(s, &out)
        case .list(let xs):
            out.append(UInt8(ascii: "["))
            open.append((xs[...], nil))
        case .object(let o):
            out.append(UInt8(ascii: "{"))
            open.append((o.values[...], o.keys))
        }
    }

    private static func quote(_ s: String, _ out: inout [UInt8]) {
        out.append(UInt8(ascii: "\""))
        for c in s.utf8 {
            switch c {
            case UInt8(ascii: "\""), UInt8(ascii: "\\"): out.append(contentsOf: [UInt8(ascii: "\\"), c])
            case 0x0A: out.append(contentsOf: "\\n".utf8)
            case 0x0D: out.append(contentsOf: "\\r".utf8)
            case 0x09: out.append(contentsOf: "\\t".utf8)
            case 0x08: out.append(contentsOf: "\\b".utf8)
            case 0x0C: out.append(contentsOf: "\\f".utf8)
            case 0..<0x20: out.append(contentsOf: ((c < 16 ? "\\u000" : "\\u00") + String(c, radix: 16)).utf8)
            default: out.append(c)
            }
        }
        out.append(UInt8(ascii: "\""))
    }
}

// ------------------------------------------------------------------ language tables and types

struct BinaryOp {
    let prec: Int
    let nonassoc: Bool
}

struct Overload {
    let op: Op
    let rule: String
    let fnret: String
}

/// A problem in an expression or type, before the loader knows where in the program it is.
struct Failure: Error {
    var message: String
    /// 0-based offset in the expression, in Unicode scalars, or nil.
    var pos: Int?
    var code: String
    var hint: String?

    init(_ m: LoadMessage, _ pos: Int? = nil, hint: String? = nil) {
        message = m.text
        code = m.code
        self.pos = pos
        self.hint = hint
    }
}

enum Lang {
    static let maxDepth = 100
    static let keywords: Set<String> = ["if", "then", "else", "true", "false", "in"]
    static let binary: [String: BinaryOp] = [
        "??": BinaryOp(prec: 1, nonassoc: false),
        "||": BinaryOp(prec: 2, nonassoc: false),
        "&&": BinaryOp(prec: 3, nonassoc: false),
        "==": BinaryOp(prec: 4, nonassoc: true),
        "!=": BinaryOp(prec: 4, nonassoc: true),
        "<": BinaryOp(prec: 4, nonassoc: true),
        "<=": BinaryOp(prec: 4, nonassoc: true),
        ">": BinaryOp(prec: 4, nonassoc: true),
        ">=": BinaryOp(prec: 4, nonassoc: true),
        "in": BinaryOp(prec: 4, nonassoc: true),
        "+": BinaryOp(prec: 5, nonassoc: false),
        "-": BinaryOp(prec: 5, nonassoc: false),
        "*": BinaryOp(prec: 6, nonassoc: false),
        "/": BinaryOp(prec: 6, nonassoc: false),
        "%": BinaryOp(prec: 6, nonassoc: false),
    ]
    static let unary: Set<String> = ["!", "-"]
    static let methods: Set<String> = ["size", "sum", "map", "filter", "all", "any", "count", "first", "last", "reverse", "take", "skip", "sort", "sort_by", "distinct", "avg", "join", "length", "upper", "lower", "trim", "contains", "starts_with", "ends_with", "index_of", "substring", "replace", "split", "time", "date", "datetime", "year", "month", "day", "hour", "minute", "second", "weekday", "add_days", "add_months", "days_between", "get", "has", "keys", "is_null", "as_bool", "as_int", "as_double", "as_string", "as_list", "abs", "min", "max", "clamp", "floor", "ceil", "round", "pow", "sqrt", "int", "double", "string"]

    // Overload resolution, precomputed by the generator: "kind:token(shapes)" -> (op, result rule, lambda result).
    // See generator/resolve.py for shapes and rules.
    static let overloads: [String: Overload] = {
        var t: [String: Overload] = [:]
        t["binary:??(json,bool)"] = Overload(op: .coalesce_bool, rule: "bool", fnret: "")
        t["binary:??(json,int)"] = Overload(op: .coalesce_int, rule: "int", fnret: "")
        t["binary:??(json,double)"] = Overload(op: .coalesce_double, rule: "double", fnret: "")
        t["binary:??(json,string)"] = Overload(op: .coalesce_string, rule: "string", fnret: "")
        t["binary:??(json,json)"] = Overload(op: .coalesce_json, rule: "json", fnret: "")
        t["binary:||(bool,bool)"] = Overload(op: .logical_or, rule: "bool", fnret: "")
        t["binary:&&(bool,bool)"] = Overload(op: .logical_and, rule: "bool", fnret: "")
        t["binary:==(bool,bool)"] = Overload(op: .eq_bool, rule: "bool", fnret: "")
        t["binary:==(int,int)"] = Overload(op: .eq_int, rule: "bool", fnret: "")
        t["binary:==(int,double)"] = Overload(op: .eq_double, rule: "bool", fnret: "")
        t["binary:==(double,int)"] = Overload(op: .eq_double, rule: "bool", fnret: "")
        t["binary:==(double,double)"] = Overload(op: .eq_double, rule: "bool", fnret: "")
        t["binary:==(string,string)"] = Overload(op: .eq_string, rule: "bool", fnret: "")
        t["binary:!=(bool,bool)"] = Overload(op: .ne_bool, rule: "bool", fnret: "")
        t["binary:!=(int,int)"] = Overload(op: .ne_int, rule: "bool", fnret: "")
        t["binary:!=(int,double)"] = Overload(op: .ne_double, rule: "bool", fnret: "")
        t["binary:!=(double,int)"] = Overload(op: .ne_double, rule: "bool", fnret: "")
        t["binary:!=(double,double)"] = Overload(op: .ne_double, rule: "bool", fnret: "")
        t["binary:!=(string,string)"] = Overload(op: .ne_string, rule: "bool", fnret: "")
        t["binary:<(int,int)"] = Overload(op: .lt_int, rule: "bool", fnret: "")
        t["binary:<(int,double)"] = Overload(op: .lt_double, rule: "bool", fnret: "")
        t["binary:<(double,int)"] = Overload(op: .lt_double, rule: "bool", fnret: "")
        t["binary:<(double,double)"] = Overload(op: .lt_double, rule: "bool", fnret: "")
        t["binary:<(string,string)"] = Overload(op: .lt_string, rule: "bool", fnret: "")
        t["binary:<=(int,int)"] = Overload(op: .le_int, rule: "bool", fnret: "")
        t["binary:<=(int,double)"] = Overload(op: .le_double, rule: "bool", fnret: "")
        t["binary:<=(double,int)"] = Overload(op: .le_double, rule: "bool", fnret: "")
        t["binary:<=(double,double)"] = Overload(op: .le_double, rule: "bool", fnret: "")
        t["binary:<=(string,string)"] = Overload(op: .le_string, rule: "bool", fnret: "")
        t["binary:>(int,int)"] = Overload(op: .gt_int, rule: "bool", fnret: "")
        t["binary:>(int,double)"] = Overload(op: .gt_double, rule: "bool", fnret: "")
        t["binary:>(double,int)"] = Overload(op: .gt_double, rule: "bool", fnret: "")
        t["binary:>(double,double)"] = Overload(op: .gt_double, rule: "bool", fnret: "")
        t["binary:>(string,string)"] = Overload(op: .gt_string, rule: "bool", fnret: "")
        t["binary:>=(int,int)"] = Overload(op: .ge_int, rule: "bool", fnret: "")
        t["binary:>=(int,double)"] = Overload(op: .ge_double, rule: "bool", fnret: "")
        t["binary:>=(double,int)"] = Overload(op: .ge_double, rule: "bool", fnret: "")
        t["binary:>=(double,double)"] = Overload(op: .ge_double, rule: "bool", fnret: "")
        t["binary:>=(string,string)"] = Overload(op: .ge_string, rule: "bool", fnret: "")
        t["binary:in(bool,list<bool>)"] = Overload(op: .in_bool, rule: "bool", fnret: "")
        t["binary:in(bool,list<?>)"] = Overload(op: .in_bool, rule: "bool", fnret: "")
        t["binary:in(int,list<int>)"] = Overload(op: .in_int, rule: "bool", fnret: "")
        t["binary:in(int,list<double>)"] = Overload(op: .in_double, rule: "bool", fnret: "")
        t["binary:in(int,list<?>)"] = Overload(op: .in_int, rule: "bool", fnret: "")
        t["binary:in(double,list<int>)"] = Overload(op: .in_double, rule: "bool", fnret: "")
        t["binary:in(double,list<double>)"] = Overload(op: .in_double, rule: "bool", fnret: "")
        t["binary:in(double,list<?>)"] = Overload(op: .in_double, rule: "bool", fnret: "")
        t["binary:in(string,list<string>)"] = Overload(op: .in_string, rule: "bool", fnret: "")
        t["binary:in(string,list<?>)"] = Overload(op: .in_string, rule: "bool", fnret: "")
        t["binary:+(int,int)"] = Overload(op: .add_int, rule: "int", fnret: "")
        t["binary:+(int,double)"] = Overload(op: .add_double, rule: "double", fnret: "")
        t["binary:+(double,int)"] = Overload(op: .add_double, rule: "double", fnret: "")
        t["binary:+(double,double)"] = Overload(op: .add_double, rule: "double", fnret: "")
        t["binary:+(string,string)"] = Overload(op: .concat_string, rule: "string", fnret: "")
        t["binary:+(list<bool>,list<bool>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<bool>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<int>,list<int>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<int>,list<double>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<int>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<double>,list<int>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<double>,list<double>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<double>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<string>,list<string>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<string>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<json>,list<json>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<json>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<*>,list<*>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<*>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<bool>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<int>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<double>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<string>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<json>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<*>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:+(list<?>,list<?>)"] = Overload(op: .concat_list, rule: "join$0$1", fnret: "")
        t["binary:-(int,int)"] = Overload(op: .sub_int, rule: "int", fnret: "")
        t["binary:-(int,double)"] = Overload(op: .sub_double, rule: "double", fnret: "")
        t["binary:-(double,int)"] = Overload(op: .sub_double, rule: "double", fnret: "")
        t["binary:-(double,double)"] = Overload(op: .sub_double, rule: "double", fnret: "")
        t["binary:*(int,int)"] = Overload(op: .mul_int, rule: "int", fnret: "")
        t["binary:*(int,double)"] = Overload(op: .mul_double, rule: "double", fnret: "")
        t["binary:*(double,int)"] = Overload(op: .mul_double, rule: "double", fnret: "")
        t["binary:*(double,double)"] = Overload(op: .mul_double, rule: "double", fnret: "")
        t["binary:/(int,int)"] = Overload(op: .div_int, rule: "int", fnret: "")
        t["binary:/(int,double)"] = Overload(op: .div_double, rule: "double", fnret: "")
        t["binary:/(double,int)"] = Overload(op: .div_double, rule: "double", fnret: "")
        t["binary:/(double,double)"] = Overload(op: .div_double, rule: "double", fnret: "")
        t["binary:%(int,int)"] = Overload(op: .mod_int, rule: "int", fnret: "")
        t["binary:%(int,double)"] = Overload(op: .mod_double, rule: "double", fnret: "")
        t["binary:%(double,int)"] = Overload(op: .mod_double, rule: "double", fnret: "")
        t["binary:%(double,double)"] = Overload(op: .mod_double, rule: "double", fnret: "")
        t["unary:!(bool)"] = Overload(op: .logical_not, rule: "bool", fnret: "")
        t["unary:-(int)"] = Overload(op: .neg_int, rule: "int", fnret: "")
        t["unary:-(double)"] = Overload(op: .neg_double, rule: "double", fnret: "")
        t["index:[](json,int)"] = Overload(op: .json_at, rule: "json", fnret: "")
        t["index:[](json,string)"] = Overload(op: .json_key, rule: "json", fnret: "")
        t["index:[](list<bool>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<int>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<double>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<string>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<json>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<*>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["index:[](list<?>,int)"] = Overload(op: .index, rule: "el$0", fnret: "")
        t["method:size(json)"] = Overload(op: .size_json, rule: "int", fnret: "")
        t["method:size(list<bool>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<int>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<double>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<string>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<json>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<*>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:size(list<?>)"] = Overload(op: .size, rule: "int", fnret: "")
        t["method:sum(list<int>)"] = Overload(op: .sum_int, rule: "int", fnret: "")
        t["method:sum(list<double>)"] = Overload(op: .sum_double, rule: "double", fnret: "")
        t["method:sum(list<?>)"] = Overload(op: .sum_int, rule: "int", fnret: "")
        t["method:map(list<bool>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<int>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<double>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<string>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<json>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<*>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:map(list<?>,fn)"] = Overload(op: .map, rule: "list$fn", fnret: "")
        t["method:filter(list<bool>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<int>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<double>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<string>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<json>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<*>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:filter(list<?>,fn)"] = Overload(op: .filter, rule: "$0", fnret: "bool")
        t["method:all(list<bool>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<int>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<double>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<string>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<json>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<*>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:all(list<?>,fn)"] = Overload(op: .all, rule: "bool", fnret: "bool")
        t["method:any(list<bool>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<int>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<double>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<string>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<json>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<*>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:any(list<?>,fn)"] = Overload(op: .any, rule: "bool", fnret: "bool")
        t["method:count(list<bool>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<int>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<double>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<string>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<json>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<*>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:count(list<?>,fn)"] = Overload(op: .count, rule: "int", fnret: "bool")
        t["method:first(list<bool>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<int>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<double>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<string>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<json>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<*>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:first(list<?>)"] = Overload(op: .first, rule: "el$0", fnret: "")
        t["method:last(list<bool>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<int>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<double>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<string>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<json>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<*>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:last(list<?>)"] = Overload(op: .last, rule: "el$0", fnret: "")
        t["method:reverse(list<bool>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<int>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<double>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<string>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<json>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<*>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:reverse(list<?>)"] = Overload(op: .reverse, rule: "$0", fnret: "")
        t["method:take(list<bool>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<int>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<double>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<string>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<json>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<*>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:take(list<?>,int)"] = Overload(op: .take, rule: "$0", fnret: "")
        t["method:skip(list<bool>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<int>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<double>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<string>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<json>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<*>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:skip(list<?>,int)"] = Overload(op: .skip, rule: "$0", fnret: "")
        t["method:sort(list<int>)"] = Overload(op: .sort_int, rule: "list<int>", fnret: "")
        t["method:sort(list<double>)"] = Overload(op: .sort_double, rule: "list<double>", fnret: "")
        t["method:sort(list<string>)"] = Overload(op: .sort_string, rule: "list<string>", fnret: "")
        t["method:sort(list<?>)"] = Overload(op: .sort_int, rule: "list<int>", fnret: "")
        t["method:sort_by(list<bool>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<int>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<double>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<string>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<json>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<*>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:sort_by(list<?>,fn)"] = Overload(op: .sort_by, rule: "$0", fnret: "int|double|string")
        t["method:distinct(list<bool>)"] = Overload(op: .distinct_bool, rule: "list<bool>", fnret: "")
        t["method:distinct(list<int>)"] = Overload(op: .distinct_int, rule: "list<int>", fnret: "")
        t["method:distinct(list<double>)"] = Overload(op: .distinct_double, rule: "list<double>", fnret: "")
        t["method:distinct(list<string>)"] = Overload(op: .distinct_string, rule: "list<string>", fnret: "")
        t["method:distinct(list<?>)"] = Overload(op: .distinct_bool, rule: "list<bool>", fnret: "")
        t["method:avg(list<int>)"] = Overload(op: .avg_int, rule: "double", fnret: "")
        t["method:avg(list<double>)"] = Overload(op: .avg_double, rule: "double", fnret: "")
        t["method:avg(list<?>)"] = Overload(op: .avg_int, rule: "double", fnret: "")
        t["method:join(list<string>,string)"] = Overload(op: .join, rule: "string", fnret: "")
        t["method:join(list<?>,string)"] = Overload(op: .join, rule: "string", fnret: "")
        t["method:length(string)"] = Overload(op: .length, rule: "int", fnret: "")
        t["method:upper(string)"] = Overload(op: .upper, rule: "string", fnret: "")
        t["method:lower(string)"] = Overload(op: .lower, rule: "string", fnret: "")
        t["method:trim(string)"] = Overload(op: .trim, rule: "string", fnret: "")
        t["method:contains(string,string)"] = Overload(op: .contains, rule: "bool", fnret: "")
        t["method:starts_with(string,string)"] = Overload(op: .starts_with, rule: "bool", fnret: "")
        t["method:ends_with(string,string)"] = Overload(op: .ends_with, rule: "bool", fnret: "")
        t["method:index_of(string,string)"] = Overload(op: .index_of, rule: "int", fnret: "")
        t["method:substring(string,int)"] = Overload(op: .substring_from, rule: "string", fnret: "")
        t["method:substring(string,int,int)"] = Overload(op: .substring, rule: "string", fnret: "")
        t["method:replace(string,string,string)"] = Overload(op: .replace, rule: "string", fnret: "")
        t["method:split(string,string)"] = Overload(op: .split, rule: "list<string>", fnret: "")
        t["method:time(string)"] = Overload(op: .time_of_string, rule: "int", fnret: "")
        t["method:date(int)"] = Overload(op: .date_of_time, rule: "string", fnret: "")
        t["method:datetime(int)"] = Overload(op: .datetime_of_time, rule: "string", fnret: "")
        t["method:year(int)"] = Overload(op: .year, rule: "int", fnret: "")
        t["method:month(int)"] = Overload(op: .month, rule: "int", fnret: "")
        t["method:day(int)"] = Overload(op: .day, rule: "int", fnret: "")
        t["method:hour(int)"] = Overload(op: .hour, rule: "int", fnret: "")
        t["method:minute(int)"] = Overload(op: .minute, rule: "int", fnret: "")
        t["method:second(int)"] = Overload(op: .second, rule: "int", fnret: "")
        t["method:weekday(int)"] = Overload(op: .weekday, rule: "int", fnret: "")
        t["method:add_days(int,int)"] = Overload(op: .add_days, rule: "int", fnret: "")
        t["method:add_months(int,int)"] = Overload(op: .add_months, rule: "int", fnret: "")
        t["method:days_between(int,int)"] = Overload(op: .days_between, rule: "int", fnret: "")
        t["method:get(json,string)"] = Overload(op: .json_get, rule: "json", fnret: "")
        t["method:has(json,string)"] = Overload(op: .json_has, rule: "bool", fnret: "")
        t["method:keys(json)"] = Overload(op: .json_keys, rule: "list<string>", fnret: "")
        t["method:is_null(json)"] = Overload(op: .json_is_null, rule: "bool", fnret: "")
        t["method:as_bool(json)"] = Overload(op: .json_as_bool, rule: "bool", fnret: "")
        t["method:as_int(json)"] = Overload(op: .json_as_int, rule: "int", fnret: "")
        t["method:as_double(json)"] = Overload(op: .json_as_double, rule: "double", fnret: "")
        t["method:as_string(json)"] = Overload(op: .json_as_string, rule: "string", fnret: "")
        t["method:as_list(json)"] = Overload(op: .json_as_list, rule: "list<json>", fnret: "")
        t["method:abs(int)"] = Overload(op: .abs_int, rule: "int", fnret: "")
        t["method:abs(double)"] = Overload(op: .abs_double, rule: "double", fnret: "")
        t["method:min(list<int>)"] = Overload(op: .min_list_int, rule: "int", fnret: "")
        t["method:min(list<double>)"] = Overload(op: .min_list_double, rule: "double", fnret: "")
        t["method:min(list<?>)"] = Overload(op: .min_list_int, rule: "int", fnret: "")
        t["method:min(int,int)"] = Overload(op: .min_int, rule: "int", fnret: "")
        t["method:min(int,double)"] = Overload(op: .min_double, rule: "double", fnret: "")
        t["method:min(double,int)"] = Overload(op: .min_double, rule: "double", fnret: "")
        t["method:min(double,double)"] = Overload(op: .min_double, rule: "double", fnret: "")
        t["method:max(list<int>)"] = Overload(op: .max_list_int, rule: "int", fnret: "")
        t["method:max(list<double>)"] = Overload(op: .max_list_double, rule: "double", fnret: "")
        t["method:max(list<?>)"] = Overload(op: .max_list_int, rule: "int", fnret: "")
        t["method:max(int,int)"] = Overload(op: .max_int, rule: "int", fnret: "")
        t["method:max(int,double)"] = Overload(op: .max_double, rule: "double", fnret: "")
        t["method:max(double,int)"] = Overload(op: .max_double, rule: "double", fnret: "")
        t["method:max(double,double)"] = Overload(op: .max_double, rule: "double", fnret: "")
        t["method:clamp(int,int,int)"] = Overload(op: .clamp_int, rule: "int", fnret: "")
        t["method:clamp(int,int,double)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(int,double,int)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(int,double,double)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(double,int,int)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(double,int,double)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(double,double,int)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:clamp(double,double,double)"] = Overload(op: .clamp_double, rule: "double", fnret: "")
        t["method:floor(int)"] = Overload(op: .floor_to_int, rule: "int", fnret: "")
        t["method:floor(double)"] = Overload(op: .floor_to_int, rule: "int", fnret: "")
        t["method:ceil(int)"] = Overload(op: .ceil_to_int, rule: "int", fnret: "")
        t["method:ceil(double)"] = Overload(op: .ceil_to_int, rule: "int", fnret: "")
        t["method:round(int)"] = Overload(op: .round_to_int, rule: "int", fnret: "")
        t["method:round(double)"] = Overload(op: .round_to_int, rule: "int", fnret: "")
        t["method:round(int,int)"] = Overload(op: .round_digits, rule: "double", fnret: "")
        t["method:round(double,int)"] = Overload(op: .round_digits, rule: "double", fnret: "")
        t["method:pow(int,int)"] = Overload(op: .pow_int, rule: "int", fnret: "")
        t["method:pow(int,double)"] = Overload(op: .pow_double, rule: "double", fnret: "")
        t["method:pow(double,int)"] = Overload(op: .pow_double, rule: "double", fnret: "")
        t["method:pow(double,double)"] = Overload(op: .pow_double, rule: "double", fnret: "")
        t["method:sqrt(int)"] = Overload(op: .sqrt_double, rule: "double", fnret: "")
        t["method:sqrt(double)"] = Overload(op: .sqrt_double, rule: "double", fnret: "")
        t["method:int(int)"] = Overload(op: .int_of_int, rule: "int", fnret: "")
        t["method:int(double)"] = Overload(op: .int_of_double, rule: "int", fnret: "")
        t["method:int(string)"] = Overload(op: .int_of_string, rule: "int", fnret: "")
        t["method:double(int)"] = Overload(op: .double_of_double, rule: "double", fnret: "")
        t["method:double(double)"] = Overload(op: .double_of_double, rule: "double", fnret: "")
        t["method:double(string)"] = Overload(op: .double_of_string, rule: "double", fnret: "")
        t["method:string(bool)"] = Overload(op: .string_of_bool, rule: "string", fnret: "")
        t["method:string(int)"] = Overload(op: .string_of_int, rule: "string", fnret: "")
        t["method:string(double)"] = Overload(op: .string_of_double, rule: "string", fnret: "")
        t["method:string(string)"] = Overload(op: .string_of_string, rule: "string", fnret: "")
        return t
    }()

    // Types are canonical strings: "bool", "int", "double", "string", "json", "list<T>", a record
    // name, or "?" for the element type of an empty list literal.
    static let primitives: Set<String> = ["bool", "int", "double", "string", "json"]

    static func isDigit(_ c: Unicode.Scalar) -> Bool { ("0"..."9").contains(c) }
    static func isIdentStart(_ c: Unicode.Scalar) -> Bool { c == "_" || ("a"..."z").contains(c) || ("A"..."Z").contains(c) }
    static func isIdentPart(_ c: Unicode.Scalar) -> Bool { isIdentStart(c) || isDigit(c) }
    static func hexDigit(_ c: Unicode.Scalar) -> UInt32? {
        switch c {
        case "0"..."9": return c.value - 0x30
        case "a"..."f": return c.value - 0x61 + 10
        case "A"..."F": return c.value - 0x41 + 10
        default: return nil
        }
    }

    /// A name that a program may declare.
    static func isName(_ s: String) -> Bool {
        guard let first = s.unicodeScalars.first else { return false }
        return isIdentStart(first) && s.unicodeScalars.allSatisfy(isIdentPart) && !keywords.contains(s)
    }

    static func isList(_ t: String) -> Bool { t.utf8.starts(with: "list<".utf8) }
    static func element(_ t: String) -> String { isList(t) ? String(t.dropFirst(5).dropLast()) : "?" }

    static func listOf(_ t: String) throws -> String {
        // Types nest at most maxDepth levels, so converting values can't exhaust the stack.
        if t.utf8.reduce(0, { $0 + ($1 == UInt8(ascii: "<") ? 1 : 0) }) + 2 > maxDepth {
            throw Failure(Msg.list_type_too_deep())
        }
        return "list<\(t)>"
    }

    static func isSpace(_ c: Unicode.Scalar) -> Bool { c == " " || c == "\t" || c == "\n" || c == "\r" }

    /// Spaces other than those: easy to paste in and hard to see, so an error of their own.
    static func isOddSpace(_ c: Unicode.Scalar) -> Bool {
        switch c.value {
        case 0x0B, 0x0C, 0x85, 0xA0, 0x1680, 0x2000...0x200B, 0x2028, 0x2029, 0x202F, 0x205F, 0x2060, 0x3000, 0xFEFF: return true
        default: return false
        }
    }

    static func oddSpace(_ c: Unicode.Scalar) -> LoadMessage {
        let hex = String(c.value, radix: 16, uppercase: true)
        return Msg.unexpected_space(c.value == 0xA0 ? "no-break space" : "space character", String(repeating: "0", count: 4 - hex.count) + hex)
    }

    /// Parses and normalises a declared type; `records` is the names of the records.
    static func parseType(_ source: String, _ records: [String]) throws -> String {
        if let c = source.unicodeScalars.first(where: isOddSpace) { throw Failure(oddSpace(c)) }
        let text = trim(source)
        let src = Array(text.unicodeScalars)
        var i = 0
        func bad() -> Failure { Failure(Msg.invalid_type(text)) }
        func token() -> String {
            while i < src.count && isSpace(src[i]) { i += 1 }
            let start = i
            if i < src.count { i += 1 }
            if start < src.count && isIdentStart(src[start]) { while i < src.count && isIdentPart(src[i]) { i += 1 } }
            return Lang.text(src[start..<i])
        }
        // "list<" is all that nests, so count the levels instead of recursing.
        var lists = 0
        var name = token()
        while name == "list" {
            if token() != "<" { throw bad() }
            lists += 1
            if lists >= maxDepth { throw Failure(Msg.type_too_deep(text)) }
            name = token()
        }
        guard let first = name.unicodeScalars.first, isIdentStart(first) else { throw bad() }
        if !primitives.contains(name) && !records.contains(name) {
            throw Failure(Msg.unknown_type(name), hint: suggest(name, primitives.union(records)))
        }
        for _ in 0..<lists {
            if token() != ">" { throw bad() }
            name = try listOf(name)
        }
        if !token().isEmpty { throw bad() }
        return name
    }

    static func text(_ scalars: ArraySlice<Unicode.Scalar>) -> String {
        var out = String.UnicodeScalarView()
        out.append(contentsOf: scalars)
        return String(out)
    }

    private static func trim(_ s: String) -> String {
        let scalars = Array(s.unicodeScalars)
        guard let start = scalars.firstIndex(where: { !isSpace($0) }),
              let end = scalars.lastIndex(where: { !isSpace($0) }) else { return "" }
        return text(scalars[start...end])
    }

    /// The smallest type both a and b fit in (int widens to double, "?" fits anything), or nil.
    static func join(_ a: String, _ b: String) -> String? {
        if a == b || b == "?" { return a }
        if a == "?" { return b }
        if (a == "int" && b == "double") || (a == "double" && b == "int") { return "double" }
        // The joined type nests no deeper than a and b do.
        if isList(a) && isList(b) { return join(element(a), element(b)).map { "list<\($0)>" } }
        return nil
    }

    static func isAssignable(_ from: String, _ to: String) -> Bool { join(from, to) == to }

    /// The coarse shape used as a key into ``overloads``.
    static func shape(_ t: String) -> String {
        if primitives.contains(t) || t == "?" { return t }
        if !isList(t) { return "*" }
        let el = element(t)
        return primitives.contains(el) || el == "?" ? t : "list<*>"
    }

    /// The closest candidate to name for a "did you mean" hint: edit distance at most
    /// max(1, length / 3) and less than the name's length; ties go to the alphabetically first.
    static func suggest(_ name: String, _ candidates: some Sequence<String>) -> String? {
        let a = Array(name.unicodeScalars)
        let limit = min(max(1, a.count / 3), a.count - 1)
        var best: (distance: Int, name: String)?
        for c in candidates {
            let d = distance(a, Array(c.unicodeScalars))
            if d > limit { continue }
            if let b = best, d > b.distance || (d == b.distance && compareStrings(c, b.name) >= 0) { continue }
            best = (d, c)
        }
        return best.map { "did you mean '\($0.name)'?" }
    }

    private static func distance(_ a: [Unicode.Scalar], _ b: [Unicode.Scalar]) -> Int {
        var prev = Array(0...b.count)
        for i in a.indices {
            var cur = [i + 1]
            for j in b.indices { cur.append(min(prev[j + 1] + 1, cur[j] + 1, prev[j] + (a[i] == b[j] ? 0 : 1))) }
            prev = cur
        }
        return prev[b.count]
    }
}

// ------------------------------------------------------------------ lexer

final class Token {
    enum Kind { case int, double, string, ident, keyword, punct, end }

    let kind: Kind
    let text: String
    let pos: Int
    let value: Value?

    init(kind: Kind, text: String, pos: Int, value: Value? = nil) {
        self.kind = kind
        self.text = text
        self.pos = pos
        self.value = value
    }

    /// Whether this is the operator, punctuation or keyword s.
    func isOp(_ s: String) -> Bool { (kind == .punct || kind == .keyword) && text == s }
}

struct Lexer {
    private let src: [Unicode.Scalar]
    private var i = 0

    /// Longest first, so "=>" and "==" win over their first characters.
    private static let punctuation: [(text: String, scalars: [Unicode.Scalar])] =
        Set(["=>", "(", ")", "[", "]", ",", ".", "?", ":"] + Lang.binary.keys + Lang.unary)
            .map { ($0, Array($0.unicodeScalars)) }
            .filter { !Lang.isIdentStart($0.1[0]) }
            .sorted { $0.1.count > $1.1.count }

    init(_ src: String) { self.src = Array(src.unicodeScalars) }

    /// The character at j, or NUL past the end.
    private func at(_ j: Int) -> Unicode.Scalar { j < src.count ? src[j] : "\0" }

    mutating func tokens() throws -> [Token] {
        var out: [Token] = []
        while true {
            while i < src.count && Lang.isSpace(src[i]) { i += 1 }
            if i >= src.count { break }
            let c = src[i]
            if Lang.isDigit(c) {
                out.append(try number())
            } else if Lang.isIdentStart(c) {
                out.append(word())
            } else if c == "'" || c == "\"" {
                out.append(try string(c))
            } else {
                out.append(try punct())
            }
        }
        out.append(Token(kind: .end, text: "end of expression", pos: src.count))
        return out
    }

    private mutating func digits() {
        while Lang.isDigit(at(i)) { i += 1 }
    }

    private mutating func number() throws -> Token {
        let start = i
        var isDouble = false
        digits()
        if at(i) == "." && Lang.isDigit(at(i + 1)) {
            isDouble = true
            i += 1
            digits()
        }
        if at(i) == "e" || at(i) == "E" {
            let j = at(i + 1) == "+" || at(i + 1) == "-" ? i + 2 : i + 1
            if Lang.isDigit(at(j)) {
                isDouble = true
                i = j
                digits()
            }
        }
        let text = Lang.text(src[start..<i])
        if Lang.isIdentStart(at(i)) { throw Failure(Msg.invalid_number("\(text)\(at(i))"), start) }
        if at(start) == "0" && i > start + 1 && Lang.isDigit(at(start + 1)) {
            throw Failure(Msg.leading_zero(text), start)
        }
        if isDouble {
            guard let v = Double(text), v.isFinite else { throw Failure(Msg.double_literal_range(text), start) }
            return Token(kind: .double, text: text, pos: start, value: .double(v))
        }
        guard let v = Int64(text), v < 1 << 53 else { throw Failure(Msg.int_literal_range(text), start) }
        return Token(kind: .int, text: text, pos: start, value: .int(v))
    }

    private mutating func word() -> Token {
        let start = i
        while Lang.isIdentPart(at(i)) { i += 1 }
        let text = Lang.text(src[start..<i])
        return Token(kind: Lang.keywords.contains(text) ? .keyword : .ident, text: text, pos: start)
    }

    private mutating func string(_ quote: Unicode.Scalar) throws -> Token {
        let start = i
        i += 1
        var out = String.UnicodeScalarView()
        while true {
            if i >= src.count { throw Failure(Msg.unterminated_string(), start) }
            let c = src[i]
            i += 1
            if c == quote { return Token(kind: .string, text: Lang.text(src[start..<i]), pos: start, value: .string(String(out))) }
            out.append(c == "\\" ? try escape() : c)
        }
    }

    /// The character an escape stands for, with i after the backslash.
    private mutating func escape() throws -> Unicode.Scalar {
        let e = at(i)
        i += 1
        switch e {
        case "\\", "'", "\"": return e
        case "n": return "\n"
        case "t": return "\t"
        case "r": return "\r"
        case "u":
            // \u{X} to \u{XXXXXX}
            let hex: ArraySlice<Unicode.Scalar> = at(i) == "{" ? src[(i + 1)...].prefix(7).prefix { $0 != "}" } : []
            let digits = hex.compactMap(Lang.hexDigit)
            guard (1...6).contains(hex.count), digits.count == hex.count, at(hex.endIndex) == "}",
                  let c = Unicode.Scalar(digits.reduce(0) { $0 * 16 + $1 })
            else { throw Failure(Msg.invalid_unicode_escape(), i - 2) }
            i = hex.endIndex + 1
            return c
        default: throw Failure(Msg.invalid_escape(i > src.count ? "" : String(e)), i - 2)
        }
    }

    private mutating func punct() throws -> Token {
        guard let p = Lexer.punctuation.first(where: { src[i...].starts(with: $0.scalars) }) else {
            throw Failure(Lang.isOddSpace(src[i]) ? Lang.oddSpace(src[i]) : Msg.unexpected_character(src[i]), i)
        }
        defer { i += p.scalars.count }
        return Token(kind: .punct, text: p.text, pos: i)
    }
}

// ------------------------------------------------------------------ parser (precedence climbing)

// The parser, checker and evaluator recurse once per level of nesting. A debug build gives every
// temporary its own place in the stack frame, so the methods that recurse leave the bulky work, such as
// putting messages together, to others: the deepest rule must fit in the 512 KB of an app's background
// thread, in a debug build too. The conformance runner checks that.

/// An untyped expression, as parsed.
final class Ast {
    enum Kind { case bool, int, double, string, name, list, member, index, call, unary, binary, cond, lambda }

    let kind: Kind
    /// The name, operator, method or lambda parameter.
    let text: String
    /// The operands, items or arguments; the condition and both branches; or a lambda's body.
    let args: [Ast]
    /// What a literal stands for.
    let value: Value?
    let pos: Int

    init(_ kind: Kind, _ text: String, _ args: [Ast], _ pos: Int) {
        self.kind = kind
        self.text = text
        self.args = args
        self.pos = pos
        value = nil
    }

    init(_ kind: Kind, _ value: Value?, _ pos: Int) {
        self.kind = kind
        self.value = value
        self.pos = pos
        text = ""
        args = []
    }
}

struct Parser {
    private let tokens: [Token]
    private var i = 0

    // Nesting is capped (see "limits" in the spec), so deep rules can't exhaust the stack here, in the
    // checker or in the evaluator. Every method that calls deeper() restores the depth when it returns.
    private var depth = 0

    init(_ src: String) throws {
        var lexer = Lexer(src)
        tokens = try lexer.tokens()
    }

    private mutating func deeper(_ pos: Int) throws {
        depth += 1
        if depth > Lang.maxDepth { throw Failure(Msg.expression_too_deep(), pos) }
    }

    private var peek: Token { tokens[i] }

    private mutating func next() -> Token {
        defer { i += 1 }
        return tokens[i]
    }

    private mutating func accept(_ text: String) -> Bool {
        if !peek.isOp(text) { return false }
        i += 1
        return true
    }

    private mutating func expect(_ text: String) throws {
        if !accept(text) { throw Failure(Msg.expected_token(text, peek.text), peek.pos) }
    }

    private func unexpected(_ t: Token) -> Failure {
        Failure(t.kind == .end ? Msg.unexpected_end() : Msg.unexpected_token(t.text), t.pos)
    }

    private func binaryOp(_ t: Token) -> BinaryOp? { t.kind == .punct || t.kind == .keyword ? Lang.binary[t.text] : nil }

    mutating func parse() throws -> Ast {
        let e = try expr()
        if peek.kind != .end { throw unexpected(peek) }
        return e
    }

    private mutating func expr() throws -> Ast {
        let saved = depth
        defer { depth = saved }
        let pos = peek.pos
        try deeper(pos)
        if accept("if") {
            let c = try expr()
            try expect("then")
            return try branches(c, "else", pos)
        }
        let c = try binary(1)
        return accept("?") ? try branches(c, ":", c.pos) : c
    }

    /// The branches of an if or ?: with the condition c.
    private mutating func branches(_ c: Ast, _ separator: String, _ pos: Int) throws -> Ast {
        let a = try expr()
        try expect(separator)
        return Ast(.cond, "", [c, a, try expr()], pos)
    }

    private mutating func binary(_ min: Int) throws -> Ast {
        let saved = depth
        defer { depth = saved }
        var l = try unary()
        while let op = binaryOp(peek), op.prec >= min {
            let t = next()
            try deeper(t.pos)
            l = Ast(.binary, t.text, [l, try binary(op.prec + 1)], t.pos)
            if op.nonassoc { try checkChain(t, op) }
        }
        return l
    }

    private func checkChain(_ t: Token, _ op: BinaryOp) throws {
        if binaryOp(peek)?.prec == op.prec {
            throw Failure(Msg.no_chaining(t.text, peek.text), peek.pos)
        }
    }

    private mutating func unary() throws -> Ast {
        let t = peek
        guard t.kind == .punct || t.kind == .keyword, Lang.unary.contains(t.text) else { return try postfix() }
        let saved = depth
        defer { depth = saved }
        i += 1
        try deeper(t.pos)
        return Ast(.unary, t.text, [try unary()], t.pos)
    }

    private mutating func postfix() throws -> Ast {
        let saved = depth
        defer { depth = saved }
        var e = try primary()
        while peek.isOp(".") || peek.isOp("[") {
            let t = next()
            try deeper(t.pos)
            e = t.text == "[" ? try index(e, t.pos) : try member(e)
        }
        return e
    }

    /// The rest of e[...], after the bracket.
    private mutating func index(_ e: Ast, _ pos: Int) throws -> Ast {
        let i = try expr()
        try expect("]")
        return Ast(.index, "[]", [e, i], pos)
    }

    /// The rest of e.name or e.name(...), after the dot.
    private mutating func member(_ e: Ast) throws -> Ast {
        let name = next()
        if name.kind != .ident { throw Failure(Msg.expected_member(name.text), name.pos) }
        return peek.isOp("(") ? Ast(.call, name.text, try callArgs([e]), name.pos) : Ast(.member, name.text, [e], name.pos)
    }

    /// The arguments in parentheses, after the ones that are already there.
    private mutating func callArgs(_ first: [Ast]) throws -> [Ast] {
        i += 1
        var args = first
        if accept(")") { return args }
        repeat { args.append(try arg()) } while accept(",")
        try expect(")")
        return args
    }

    private mutating func arg() throws -> Ast {
        let t = peek
        if t.kind != .ident || !tokens[i + 1].isOp("=>") { return try expr() }
        i += 2
        return Ast(.lambda, t.text, [try expr()], t.pos)
    }

    private mutating func primary() throws -> Ast {
        let t = next()
        switch t.kind {
        case .int: return Ast(.int, t.value, t.pos)
        case .double: return Ast(.double, t.value, t.pos)
        case .string: return Ast(.string, t.value, t.pos)
        // f(a, b) is the same call as a.f(b).
        case .ident: return peek.isOp("(") ? Ast(.call, t.text, try callArgs([]), t.pos) : Ast(.name, t.text, [], t.pos)
        default: return try bracketed(t)
        }
    }

    /// true, false, (...) or [...], which starts with t.
    private mutating func bracketed(_ t: Token) throws -> Ast {
        if t.isOp("(") {
            let e = try expr()
            try expect(")")
            return e
        }
        if t.isOp("[") { return Ast(.list, "", try items(), t.pos) }
        if t.isOp("true") || t.isOp("false") { return Ast(.bool, .bool(t.text == "true"), t.pos) }
        throw unexpected(t)
    }

    private mutating func items() throws -> [Ast] {
        var items: [Ast] = []
        if accept("]") { return items }
        repeat { items.append(try expr()) } while accept(",")
        try expect("]")
        return items
    }
}

// ------------------------------------------------------------------ checker: Ast -> typed nodes

/// A name's slot and type; type nil if its definition failed to load.
struct Slot {
    let index: Int
    let type: String?
}

struct HostFunction {
    let params: [String]
    let ret: String
    let fn: JetFunction
}

/// A step that uses a name whose own definition failed: not reported again.
struct Skipped: Error {}

final class Checker {
    /// The inputs and steps checked so far.
    var globals: [String: Slot] = [:]
    /// Number of lambda slots allocated.
    private(set) var locals = 0
    /// Every input and step name, checked or not, for hints.
    var names: [String] = []

    private let records: [String: [Field]]
    private let hosts: [String: HostFunction]
    private let convs: Conv.Factory
    private var constant = false  // while checking an input default

    init(_ records: [String: [Field]], _ hosts: [String: HostFunction], _ convs: Conv.Factory) {
        self.records = records
        self.hosts = hosts
        self.convs = convs
    }

    func checkDefault(_ a: Ast) throws -> Node {
        constant = true
        defer { constant = false }
        return try check(a, [:])
    }

    func check(_ a: Ast, _ scope: [String: Slot]) throws -> Node {
        switch a.kind {
        case .bool, .int, .double, .string: return literal(a)
        case .list: return try list(a, scope)
        case .name: return try name(a, scope)
        case .member: return try member(a, scope)
        case .cond: return try cond(a, scope)
        case .binary: return try resolve("binary", a, scope)
        case .unary: return try resolve("unary", a, scope)
        case .index: return try resolve("index", a, scope)
        case .call: return try call(a, scope)
        case .lambda: throw Failure(Msg.unexpected_lambda(), a.pos)
        }
    }

    private func checkAll(_ asts: [Ast], _ scope: [String: Slot]) throws -> [Node] {
        var nodes: [Node] = []
        for a in asts { nodes.append(try check(a, scope)) }
        return nodes
    }

    private func literal(_ a: Ast) -> Node { LitNode(a.value!, "\(a.kind)") }

    private func list(_ a: Ast, _ scope: [String: Slot]) throws -> Node {
        var type = "?"
        var nodes: [Node] = []
        for x in a.args {
            let n = try check(x, scope)
            type = try joinItem(type, n, x.pos)
            nodes.append(n)
        }
        return ListNode(nodes, try Lang.listOf(type))
    }

    private func joinItem(_ type: String, _ n: Node, _ pos: Int) throws -> String {
        guard let t = Lang.join(type, n.type) else { throw Failure(Msg.list_items_differ(type, n.type), pos) }
        return t
    }

    private func cond(_ a: Ast, _ scope: [String: Slot]) throws -> Node {
        let c = try check(a.args[0], scope)
        if c.type != "bool" { throw notBool(c, a.args[0].pos) }
        let x = try check(a.args[1], scope)
        return try condNode(c, x, try check(a.args[2], scope), a.pos)
    }

    private func notBool(_ c: Node, _ pos: Int) -> Failure { Failure(Msg.condition_not_bool(c.type), pos) }

    private func condNode(_ c: Node, _ a: Node, _ b: Node, _ pos: Int) throws -> Node {
        guard let t = Lang.join(a.type, b.type) else {
            throw Failure(Msg.branches_differ(a.type, b.type), pos)
        }
        return CondNode(c, a, b, t)
    }

    private func name(_ a: Ast, _ scope: [String: Slot]) throws -> Node {
        let name = a.text
        if constant { throw Failure(Msg.not_constant(name), a.pos) }
        if let l = scope[name] { return LocalNode(l.index, l.type!) }
        guard let g = globals[name] else {
            throw Failure(Msg.unknown_name(name), a.pos, hint: Lang.suggest(name, scope.keys + names))
        }
        guard let type = g.type else { throw Skipped() }
        return GlobalNode(g.index, type)
    }

    private func member(_ a: Ast, _ scope: [String: Slot]) throws -> Node { try field(a, of: try check(a.args[0], scope)) }

    private func field(_ a: Ast, of obj: Node) throws -> Node {
        if obj.type == "json" {
            // j.key is sugar for j['key'].
            let hit = Lang.overloads["index:[](json,string)"]!
            return OpNode(hit.op, [obj, LitNode(.string(a.text), "string")], hit.rule)
        }
        let fields = records[obj.type] ?? []
        guard let i = fields.firstIndex(where: { $0.name == a.text }) else {
            throw Failure(Msg.unknown_field(obj.type, a.text), a.pos, hint: Lang.suggest(a.text, fields.map(\.name)))
        }
        return FieldNode(obj, i, fields[i].type)
    }

    private func call(_ a: Ast, _ scope: [String: Slot]) throws -> Node {
        if Lang.methods.contains(a.text) && !a.args.isEmpty { return try resolve("method", a, scope) }
        let host = try findHost(a)
        return try self.host(a, host, try checkAll(a.args, scope))
    }

    private func findHost(_ a: Ast) throws -> HostFunction {
        if a.args.isEmpty { throw Failure(Msg.no_arguments(a.text), a.pos) }
        guard let host = hosts[a.text] else {
            throw Failure(Msg.unknown_method(a.text), a.pos, hint: Lang.suggest(a.text, Lang.methods.union(hosts.keys)))
        }
        if let lambda = a.args.first(where: { $0.kind == .lambda }) {
            throw Failure(Msg.host_lambda(a.text), lambda.pos)
        }
        return host
    }

    /// The types a method is called with, for a message: `int with (string)`.
    private func callTypes(_ types: [String]) -> String {
        types[0] + (types.count > 1 ? " with (\(types.dropFirst().joined(separator: ", ")))" : "")
    }

    /// A call to a function registered by the app: arguments must fit its declared signature.
    private func host(_ a: Ast, _ host: HostFunction, _ args: [Node]) throws -> Node {
        // Any value can be handed to a json parameter.
        if args.count != host.params.count || !zip(args, host.params).allSatisfy({ $1 == "json" || Lang.isAssignable($0.type, $1) }) {
            let signature = "\(host.params[0]).\(a.text)(\(host.params.dropFirst().joined(separator: ", ")))"
            throw Failure(Msg.no_host_method(a.text, callTypes(args.map(\.type)), signature), a.pos)
        }
        let params = zip(args, host.params).map { convs.of($1 == "json" ? $0.type : $1) }
        return HostNode(a.text, host.fn, args, params: params, ret: convs.of(host.ret), host.ret)
    }

    /// A call to an operator or method: checks its arguments, and looks it up in the generated overload table.
    private func resolve(_ kind: String, _ a: Ast, _ scope: [String: Slot]) throws -> Node {
        var args: [Node?] = []
        for x in a.args { args.append(x.kind == .lambda ? nil : try check(x, scope)) }
        let hit = try overload(kind, a, args)
        for i in args.indices where args[i] == nil { args[i] = try lambda(a, i, args[0], hit, scope) }
        return try opNode(kind, a, hit, args)
    }

    private func noMatch(_ kind: String, _ a: Ast, _ args: [Node?]) -> Failure {
        let types = args.map { $0?.type ?? "fn" }
        return Failure(kind == "method" ? Msg.no_method(a.text, callTypes(types)) : Msg.no_operator(a.text, types.joined(separator: " and ")), a.pos)
    }

    /// The overload for these arguments; nil stands for a lambda.
    private func overload(_ kind: String, _ a: Ast, _ args: [Node?]) throws -> Overload {
        let shapes = args.map { $0.map { Lang.shape($0.type) } ?? "fn" }
        guard let hit = Lang.overloads["\(kind):\(a.text)(\(shapes.joined(separator: ",")))"] else { throw noMatch(kind, a, args) }
        return hit
    }

    /// Applies the overload's result rule.
    private func opNode(_ kind: String, _ a: Ast, _ hit: Overload, _ args: [Node?]) throws -> Node {
        let nodes = args.compactMap { $0 }
        let type: String?
        switch hit.rule {
        case "$0": type = nodes[0].type
        case "el$0": type = Lang.element(nodes[0].type)
        case "join$0$1": type = Lang.join(nodes[0].type, nodes[1].type)
        case "list$fn": type = try Lang.listOf((nodes[1] as! LambdaNode).body.type)
        default: type = hit.rule
        }
        guard let type else { throw noMatch(kind, a, args) }
        return OpNode(hit.op, nodes, type)
    }

    /// Argument i of a call, a lambda that gets the items of list.
    private func lambda(_ call: Ast, _ i: Int, _ list: Node?, _ hit: Overload, _ scope: [String: Slot]) throws -> Node {
        let slot = locals
        let node = try check(call.args[i].args[0], try bind(call, i, list, scope))
        try checkResult(call, i, hit, node)
        return LambdaNode(slot, node)
    }

    /// The scope inside a lambda: its parameter gets the next slot.
    private func bind(_ call: Ast, _ i: Int, _ list: Node?, _ scope: [String: Slot]) throws -> [String: Slot] {
        let param = call.args[i].text
        let type = Lang.element(list?.type ?? "?")
        if type.utf8.contains(UInt8(ascii: "?")) { throw Failure(Msg.unknown_item_type(), call.pos) }
        if scope[param] != nil || globals[param] != nil {
            throw Failure(Msg.shadowing(param), call.args[i].pos)
        }
        var inner = scope
        inner[param] = Slot(index: locals, type: type)
        locals += 1
        return inner
    }

    private func checkResult(_ call: Ast, _ i: Int, _ hit: Overload, _ body: Node) throws {
        let wanted = hit.fnret.split(separator: "|").map(String.init)  // e.g. "int|double|string": any of them
        if !wanted.isEmpty && !wanted.contains(where: { Lang.isAssignable(body.type, $0) }) {
            throw Failure(Msg.wrong_lambda_result(call.text, wanted.joined(separator: " or "), body.type), call.args[i].args[0].pos)
        }
    }
}

// ------------------------------------------------------------------ program loading

/// Loads and checks one program, collecting problems.
final class Loader {
    private static let topKeys = ["jet", "description", "types", "inputs", "steps", "outputs"]

    private let functions: [String: JetFunction]
    private var problems: [JetProblem] = []
    private var names = Set<String>()

    init(_ functions: [String: JetFunction]) { self.functions = functions }

    /// Runs f; a ``Failure`` becomes a problem at `path` and the result is nil.
    /// `source` is the expression that error positions point into, for line and column.
    @discardableResult
    private func at<T>(_ path: String, _ source: String = "", _ f: () throws -> T) -> T? {
        do {
            return try f()
        } catch let e as Failure {
            var p = JetProblem(code: e.code, message: e.message, path: path, hint: e.hint)
            if let pos = e.pos {
                let lines = source.unicodeScalars.prefix(pos).split(separator: "\n", omittingEmptySubsequences: false)
                p.line = lines.count
                p.column = lines.last!.count + 1
            }
            problems.append(p)
        } catch {
            // Skipped: the problem is reported where it is.
        }
        return nil
    }

    private func declare(_ name: String, _ path: String) -> Bool {
        at(path) {
            if !Lang.isName(name) { throw Failure(Msg.invalid_name(name)) }
            if !names.insert(name).inserted { throw Failure(Msg.duplicate_name(name)) }
            return true
        } ?? false
    }

    private func object(_ v: JetValue?, _ path: String) -> JetObject? {
        at(path) {
            guard case .object(let o)? = v else { throw Failure(Msg.expected_object()) }
            return o
        }
    }

    func load(_ source: JetValue) -> Result<Loaded, JetError> {
        let program = loadProgram(source)
        if let program, problems.isEmpty { return .success(program) }
        return .failure(JetError(problems: problems.sorted(by: Loader.byLocation)))
    }

    // Problem order, the same in every runtime: by section in reading order, then by path, then by position.
    private static let sections = ["program", "types", "inputs", "steps", "outputs"]

    private static func byLocation(_ a: JetProblem, _ b: JetProblem) -> Bool {
        func section(_ p: JetProblem) -> Int { sections.firstIndex { p.path.utf8.starts(with: $0.utf8) } ?? 0 }
        if section(a) != section(b) { return section(a) < section(b) }
        let byPath = compareStrings(a.path, b.path)
        return byPath != 0 ? byPath < 0 : (a.line ?? 0, a.column ?? 0) < (b.line ?? 0, b.column ?? 0)
    }

    private func loadProgram(_ source: JetValue) -> Loaded? {
        guard let prog = object(source, "program") else { return nil }
        let isJet: Void? = at("program") {
            if let key = prog.keys.filter({ !Loader.topKeys.contains($0) }).min(by: { compareStrings($0, $1) < 0 }) {
                throw Failure(Msg.unknown_key(key), hint: Lang.suggest(key, Loader.topKeys))
            }
            guard case .string(JetProgram.version)? = prog["jet"] else { throw Failure(Msg.wrong_version()) }
        }
        if isJet == nil { return nil }

        // Problems in the records make every later check unreliable, so they end the check.
        guard let types = object(prog["types"] ?? [:], "types"), let records = records(types) else { return nil }
        let recordNames = records.map(\.name)
        let fields = Dictionary(uniqueKeysWithValues: records.map { ($0.name, $0.fields) })
        let convs = Conv.Factory(fields)
        guard let hosts = hosts(recordNames) else { return nil }
        let checker = Checker(fields, hosts, convs)

        var inputs: [Input] = []
        for (name, spec) in object(prog["inputs"] ?? [:], "inputs") ?? [:] where declare(name, "inputs.\(name)") {
            checker.names.append(name)
            let input = at("inputs.\(name)", spec.stringValue ?? "") { try self.input(name, spec, recordNames, checker, convs) }
            checker.globals[name] = Slot(index: checker.globals.count, type: input?.type)
            if let input { inputs.append(input) }
        }
        let steps = steps(object(prog["steps"], "steps") ?? [:], checker)
        let outputs = outputs(prog["outputs"], checker.globals, convs)
        return Loaded(records: records, inputs: inputs, steps: steps, outputs: outputs, locals: checker.locals, convs: convs)
    }

    /// The declared records, or nil if any has a problem.
    private func records(_ types: JetObject) -> [Record]? {
        for name in types.keys {
            at("types.\(name)") {
                if Lang.primitives.contains(name) || name == "list" { throw Failure(Msg.builtin_type(name)) }
            }
            _ = declare(name, "types.\(name)")
        }
        let records = types.map { name, spec in
            Record(name: name, fields: (object(spec, "types.\(name)") ?? [:]).compactMap { field, type in
                at("types.\(name).\(field)") {
                    if !Lang.isName(field) { throw Failure(Msg.invalid_field_name(field)) }
                    guard case .string(let type) = type else { throw Failure(Msg.expected_field_type()) }
                    return Field(name: field, type: try Lang.parseType(type, types.keys))
                }
            })
        }
        if !problems.isEmpty { return nil }

        let fields = Dictionary(uniqueKeysWithValues: records.map { ($0.name, $0.fields) })
        // How deeply each record nests other records (1 for none); 0 while it is being worked out. Records and
        // fields go in name order, so which of several cycles is reported doesn't depend on how the JSON is written.
        var heights: [String: Int] = [:]
        let tooDeep = Failure(Msg.records_too_deep())
        func visit(_ name: String, _ path: [String]) throws -> Int {
            if let known = heights[name] {
                if known == 0 { throw Failure(Msg.record_cycle((path + [name]).joined(separator: " -> "))) }
                return known
            }
            if path.count >= Lang.maxDepth { throw tooDeep }
            heights[name] = 0
            var height = 1
            // A record directly containing itself could never be built; list<Self> is fine.
            for f in fields[name]!.sorted(by: { compareStrings($0.name, $1.name) < 0 }) where fields[f.type] != nil { height = max(height, 1 + (try visit(f.type, path + [name]))) }
            if height > Lang.maxDepth { throw tooDeep }
            heights[name] = height
            return height
        }
        for r in records.sorted(by: { compareStrings($0.name, $1.name) < 0 }) where at("types.\(r.name)", "", { try visit(r.name, []) }) == nil { return nil }
        return records
    }

    /// The app's functions, or nil if one has a bad name or signature. That is a bug in the app, not in the rules.
    private func hosts(_ records: [String]) -> [String: HostFunction]? {
        var out: [String: HostFunction] = [:]
        for (name, fn) in functions.sorted(by: { compareStrings($0.key, $1.key) < 0 }) {
            do {
                let (params, ret) = try Loader.parseSignature(name, fn.signature, records)
                out[name] = HostFunction(params: params, ret: ret, fn: fn)
            } catch {
                let e = error as? Failure
                problems.append(JetProblem(code: "invalid_function", message: "function '\(name)': \(e?.message ?? "\(error)")", path: "program", hint: e?.hint))
                return nil
            }
        }
        return out
    }

    /// Parses a host function signature such as "string, string -> bool" into its parameters and result.
    static func parseSignature(_ name: String, _ signature: String, _ records: [String]) throws -> (params: [String], ret: String) {
        if !Lang.isName(name) { throw Failure(Msg.function_name()) }
        if Lang.methods.contains(name) { throw Failure(Msg.function_builtin(name)) }
        guard let arrow = signature.range(of: "->", options: [.backwards, .literal]) else {
            throw Failure(Msg.function_signature())
        }
        // No type has a comma in it, so every comma separates two parameters.
        let params = signature[..<arrow.lowerBound].unicodeScalars.split(separator: ",")
            .filter { !$0.allSatisfy(\.properties.isWhitespace) }
            .map { String($0) }
        if params.isEmpty { throw Failure(Msg.function_parameters()) }
        return (try params.map { try Lang.parseType($0, records) }, try Lang.parseType(String(signature[arrow.upperBound...]), records))
    }

    private func input(_ name: String, _ spec: JetValue, _ records: [String], _ checker: Checker, _ convs: Conv.Factory) throws -> Input {
        guard case .string(let spec) = spec else { throw Failure(Msg.expected_input_type()) }
        let scalars = Array(spec.unicodeScalars)
        guard let eq = scalars.firstIndex(of: "=") else {
            let type = try Lang.parseType(spec, records)
            return Input(name: name, type: type, conv: convs.of(type), fallback: nil)
        }
        let type = try Lang.parseType(Lang.text(scalars[..<eq]), records)
        let fallback: Node
        do {
            var parser = try Parser(Lang.text(scalars[(eq + 1)...]))
            fallback = try checker.checkDefault(try parser.parse())
        } catch var e as Failure {
            if let pos = e.pos { e.pos = pos + eq + 1 }
            throw e
        }
        if !Lang.isAssignable(fallback.type, type) { throw Failure(Msg.wrong_default_type(type, fallback.type), eq + 1) }
        return Input(name: name, type: type, conv: convs.of(type), fallback: fallback)
    }

    /// Parses all steps, then checks them in dependency order, which is also the order they are evaluated in.
    /// (JSON objects are unordered, so declaration order means nothing.)
    private func steps(_ specs: JetObject, _ checker: Checker) -> [Node] {
        var sources: [String: String] = [:]
        var asts: [String: Ast] = [:]
        for (name, spec) in specs where declare(name, "steps.\(name)") {
            checker.names.append(name)
            sources[name] = spec.stringValue ?? ""
            asts[name] = at("steps.\(name)", sources[name]!) {
                guard case .string(let src) = spec else { throw Failure(Msg.expected_expression()) }
                var parser = try Parser(src)
                return try parser.parse()
            }
        }
        func refs(_ a: Ast, _ found: inout Set<String>) {
            if a.kind == .name && sources[a.text] != nil { found.insert(a.text) }
            for c in a.args { refs(c, &found) }
        }
        let deps = asts.mapValues { ast -> [String] in
            var found = Set<String>()
            refs(ast, &found)
            return found.sorted()
        }

        var steps: [Node] = []
        var inCycle = Set<String>()
        /// Checks a step whose dependencies are done.
        func add(_ name: String) {
            var node: Node?
            if let ast = asts[name], !inCycle.contains(name) {
                node = at("steps.\(name)", sources[name]!) {
                    let n = try checker.check(ast, [:])
                    if n.type.utf8.contains(UInt8(ascii: "?")) { throw Failure(Msg.unknown_item_type(), 0) }
                    return n
                }
            }
            checker.globals[name] = Slot(index: checker.globals.count, type: node?.type)
            if let node { steps.append(node) }
        }
        // Depth first, with its own stack: a long chain of steps would otherwise exhaust the thread's.
        for root in sources.keys.sorted() where checker.globals[root] == nil {
            var path = [root]
            var visiting: Set = [root]
            var pending = [(deps[root] ?? [])[...]]
            while let name = path.last {
                guard let dep = pending[pending.count - 1].popFirst() else {
                    add(name)
                    path.removeLast()
                    pending.removeLast()
                    visiting.remove(name)
                    continue
                }
                if checker.globals[dep] != nil { continue }
                if visiting.insert(dep).inserted {
                    path.append(dep)
                    pending.append((deps[dep] ?? [])[...])
                    continue
                }
                let members = path[path.firstIndex(of: dep)!...]
                at("steps.\(dep)") { throw Failure(Msg.circular_reference((members + [dep]).joined(separator: " -> "))) }
                inCycle.formUnion(members)
            }
        }
        return steps
    }

    private func outputs(_ spec: JetValue?, _ globals: [String: Slot], _ convs: Conv.Factory) -> [Output] {
        let names: [JetValue] = at("outputs") {
            guard case .list(let names)? = spec else { throw Failure(Msg.expected_names()) }
            return names
        } ?? []
        var seen = Set<String>()
        return names.enumerated().compactMap { (i, item) -> Output? in
            at("outputs[\(i)]") {
                guard case .string(let name) = item else { throw Failure(Msg.expected_name()) }
                if !seen.insert(name).inserted { throw Failure(Msg.duplicate_output(name)) }
                guard let g = globals[name] else {
                    throw Failure(Msg.unknown_name(name), hint: Lang.suggest(name, globals.keys))
                }
                guard let type = g.type else { throw Skipped() }
                return Output(name: name, slot: g.index, conv: convs.of(type))
            }
        }
    }
}
