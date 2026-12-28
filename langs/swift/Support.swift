// Shared helpers for the Swift runtime. Spliced into Jet.swift by the generator.
// jet:ide-only:begin
import Foundation
// jet:ide-only:end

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
    private static let perText: Int64 = @@WORK_TEXT@@  // characters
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
