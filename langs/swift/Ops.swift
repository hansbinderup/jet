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
// jet:ide-only:begin
import Foundation

enum Ops {
// jet:ide-only:end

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
// jet:ide-only:begin
}
// jet:ide-only:end
