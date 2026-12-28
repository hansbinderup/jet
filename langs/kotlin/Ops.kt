// Kotlin implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it with the arguments in signature order:
//
//   bool -> Boolean   int -> Long   double -> Double (ints are converted first)
//   string -> String   list<T> -> List<Any?>   record -> Rec
//   json -> Any? holding null, Boolean, Long, Double, String, List<Any?> or
//           Map<String, Any?>
//   T (any element) -> Any?
//   lazy operand -> a function returning the value
//   fn<T, R> -> Fn, called with one element
//   Work, for overloads that count work themselves ("work": "own")
//
// A list<double> can hold Longs (an int list widened to double), so read its
// elements with num(x). Untagged helpers are fine. Everything here is private to
// the runtime: the generator places this file inside `internal object Ops`.
//
// Only use what Java 8 and Android 5 (API 21) have: no Math.floorMod, List.sort,
// Map.getOrDefault, ... CI checks the compiled runtime against API 21.
// jet:ide-only:begin
@file:Suppress("FunctionName")

package io.github.hansbinderup.jet

import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.floor
import kotlin.math.pow
import kotlin.math.sqrt
import kotlin.math.truncate

internal object Ops {
// jet:ide-only:end

// ---------------------------------------------------------------- helpers

private const val MAX_EXACT = (1L shl 53) - 1  // ints are exact only up to 2^53 on every runtime (JS numbers are doubles)

private fun overflow(): Nothing = fail(Msg.integer_overflow())

/** A number as double: the elements of a list of doubles may still be Longs. */
internal fun num(x: Any?): Double = (x as Number).toDouble()

@Suppress("UNCHECKED_CAST")
internal fun list(x: Any?): List<Any?> = x as List<Any?>

// ---------------------------------------------------------------- logic

// jet:op logical_or
private inline fun logical_or(a: Boolean, b: () -> Boolean): Boolean = a || b()
// jet:op logical_and
private inline fun logical_and(a: Boolean, b: () -> Boolean): Boolean = a && b()
// jet:op logical_not
private fun logical_not(a: Boolean): Boolean = !a

// ---------------------------------------------------------------- equality and order

// jet:op eq_bool
private fun eq_bool(a: Boolean, b: Boolean): Boolean = a == b
// jet:op eq_int
private fun eq_int(a: Long, b: Long): Boolean = a == b
// jet:op eq_double
private fun eq_double(a: Double, b: Double): Boolean = a == b
// jet:op eq_string
private fun eq_string(a: String, b: String): Boolean = a == b

// jet:op ne_bool
private fun ne_bool(a: Boolean, b: Boolean): Boolean = a != b
// jet:op ne_int
private fun ne_int(a: Long, b: Long): Boolean = a != b
// jet:op ne_double
private fun ne_double(a: Double, b: Double): Boolean = a != b
// jet:op ne_string
private fun ne_string(a: String, b: String): Boolean = a != b

// Strings compare by code point (compareStrings), as the spec requires.
// jet:op lt_int
private fun lt_int(a: Long, b: Long): Boolean = a < b
// jet:op lt_double
private fun lt_double(a: Double, b: Double): Boolean = a < b
// jet:op lt_string
private fun lt_string(a: String, b: String): Boolean = compareStrings(a, b) < 0

// jet:op le_int
private fun le_int(a: Long, b: Long): Boolean = a <= b
// jet:op le_double
private fun le_double(a: Double, b: Double): Boolean = a <= b
// jet:op le_string
private fun le_string(a: String, b: String): Boolean = compareStrings(a, b) <= 0

// jet:op gt_int
private fun gt_int(a: Long, b: Long): Boolean = a > b
// jet:op gt_double
private fun gt_double(a: Double, b: Double): Boolean = a > b
// jet:op gt_string
private fun gt_string(a: String, b: String): Boolean = compareStrings(a, b) > 0

// jet:op ge_int
private fun ge_int(a: Long, b: Long): Boolean = a >= b
// jet:op ge_double
private fun ge_double(a: Double, b: Double): Boolean = a >= b
// jet:op ge_string
private fun ge_string(a: String, b: String): Boolean = compareStrings(a, b) >= 0

// jet:op in_bool
private fun in_bool(x: Boolean, xs: List<Any?>): Boolean = xs.contains(x)
// jet:op in_int
private fun in_int(x: Long, xs: List<Any?>): Boolean = xs.contains(x)
// jet:op in_double
private fun in_double(x: Double, xs: List<Any?>): Boolean = xs.any { num(it) == x }
// jet:op in_string
private fun in_string(x: String, xs: List<Any?>): Boolean = xs.contains(x)

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
private fun add_int(a: Long, b: Long): Long {
    val r = a + b
    if ((a xor r) and (b xor r) < 0) overflow()
    return r
}
// jet:op add_double
private fun add_double(a: Double, b: Double): Double = a + b
// jet:op concat_string
private fun concat_string(a: String, b: String): String = a + b
// jet:op concat_list
private fun concat_list(a: List<Any?>, b: List<Any?>): List<Any?> = a + b

// jet:op sub_int
private fun sub_int(a: Long, b: Long): Long {
    val r = a - b
    if ((a xor b) and (a xor r) < 0) overflow()
    return r
}
// jet:op sub_double
private fun sub_double(a: Double, b: Double): Double = a - b

// jet:op mul_int
private fun mul_int(a: Long, b: Long): Long {
    val r = a * b
    // Only operands beyond 31 bits can overflow; then check by dividing back.
    if ((abs(a) or abs(b)) ushr 31 != 0L && ((b != 0L && r / b != a) || (a == Long.MIN_VALUE && b == -1L))) overflow()
    return r
}
// jet:op mul_double
private fun mul_double(a: Double, b: Double): Double = a * b

// jet:op div_int
private fun div_int(a: Long, b: Long): Long {
    if (b == 0L) fail(Msg.division_by_zero())
    if (a == Long.MIN_VALUE && b == -1L) overflow()
    return a / b  // truncates toward zero, as Jet's does
}
// jet:op div_double
private fun div_double(a: Double, b: Double): Double = a / b  // IEEE: x / 0 is +-inf, 0 / 0 is nan

// jet:op mod_int
private fun mod_int(a: Long, b: Long): Long {
    if (b == 0L) fail(Msg.modulo_by_zero())
    return a % b  // sign follows a
}
// jet:op mod_double
private fun mod_double(a: Double, b: Double): Double = a % b  // fmod: x % 0 and inf % x are nan

// jet:op neg_int
private fun neg_int(a: Long): Long = if (a == Long.MIN_VALUE) overflow() else -a
// jet:op neg_double
private fun neg_double(a: Double): Double = -a

// ---------------------------------------------------------------- lists

// jet:op index
private fun index(xs: List<Any?>, i: Long): Any? {
    if (i < 0 || i >= xs.size) fail(Msg.index_out_of_range(i, xs.size))
    return xs[i.toInt()]
}

// jet:op size
private fun size(xs: List<Any?>): Long = xs.size.toLong()

// jet:op sum_int
private fun sum_int(xs: List<Any?>): Long {
    var s = 0L
    for (x in xs) s = add_int(s, x as Long)
    return s
}

// jet:op sum_double
private fun sum_double(xs: List<Any?>): Double {
    var s = 0.0
    for (x in xs) s += num(x)  // plain left-to-right addition, like every other runtime
    return s
}

// jet:op map
private fun map(xs: List<Any?>, f: Fn): List<Any?> = xs.map { f(it) }
// jet:op filter
private fun filter(xs: List<Any?>, f: Fn): List<Any?> = xs.filter { f(it) as Boolean }
// jet:op all
private fun all(xs: List<Any?>, f: Fn): Boolean = xs.all { f(it) as Boolean }
// jet:op any
private fun any(xs: List<Any?>, f: Fn): Boolean = xs.any { f(it) as Boolean }

// ---------------------------------------------------------------- list helpers

private fun nonEmpty(xs: List<Any?>, what: String): List<Any?> = if (xs.isEmpty()) fail(Msg.empty_list(what)) else xs

private fun countOk(n: Long, what: String): Int {
    if (n < 0) fail(Msg.negative_count(what, n))
    return minOf(n, Int.MAX_VALUE.toLong()).toInt()
}

/** Numbers ascending with NaN last; 0.0 and -0.0 are equal (Double.compareTo says otherwise). */
private fun compareNumbers(a: Double, b: Double): Int = when {
    a < b -> -1
    a > b -> 1
    a == b -> 0
    else -> a.isNaN().compareTo(b.isNaN())
}

private fun compareKeys(a: Any?, b: Any?): Int = when {
    a is Long && b is Long -> a.compareTo(b)
    a is String -> compareStrings(a, b as String)
    else -> compareNumbers(num(a), num(b))
}

/** Drops repeats, keeping the first of each. All NaNs count as one value, as do 0.0 and -0.0. */
private fun unique(xs: List<Any?>): List<Any?> = xs.distinctBy { if (it is Double && it == 0.0) 0.0 else it }

private fun smallest(xs: List<Any?>, what: String, sign: Int): Double {
    var m = num(nonEmpty(xs, what)[0])
    for (o in xs) {
        val x = num(o)
        if (m.isNaN() || x.isNaN()) return Double.NaN
        if (sign * x < sign * m) m = x
    }
    return m
}

// jet:op count
private fun count(xs: List<Any?>, f: Fn): Long = xs.count { f(it) as Boolean }.toLong()

// jet:op first
private fun first(xs: List<Any?>): Any? = nonEmpty(xs, "first()")[0]
// jet:op last
private fun last(xs: List<Any?>): Any? = nonEmpty(xs, "last()")[xs.size - 1]
// jet:op reverse
private fun reverse(xs: List<Any?>): List<Any?> = List(xs.size) { xs[xs.size - 1 - it] }
// jet:op take
private fun take(xs: List<Any?>, n: Long): List<Any?> = xs.take(countOk(n, "take()"))
// jet:op skip
private fun skip(xs: List<Any?>, n: Long): List<Any?> = xs.drop(countOk(n, "skip()"))

// sortedWith is stable.
// jet:op sort_int
private fun sort_int(xs: List<Any?>): List<Any?> = xs.sortedWith(::compareKeys)
// jet:op sort_double
private fun sort_double(xs: List<Any?>): List<Any?> = xs.map { num(it) }.sortedWith(::compareNumbers)
// jet:op sort_string
private fun sort_string(xs: List<Any?>): List<Any?> = xs.sortedWith(::compareKeys)

// jet:op sort_by
private fun sort_by(xs: List<Any?>, f: Fn, work: Work): List<Any?> {
    var keys = xs.map { x -> f(x).also { if (it is String) work.text(it) } }  // once per element, in order
    // Ints among doubles compare as doubles, all of them: with some exact, there would be no one order.
    if (keys.any { it is Double }) keys = keys.map { num(it) }
    return xs.indices.sortedWith { i, j -> compareKeys(keys[i], keys[j]) }.map { xs[it] }
}

// jet:op distinct_bool
private fun distinct_bool(xs: List<Any?>): List<Any?> = unique(xs)
// jet:op distinct_int
private fun distinct_int(xs: List<Any?>): List<Any?> = unique(xs)
// jet:op distinct_double
private fun distinct_double(xs: List<Any?>): List<Any?> = unique(xs.map { num(it) })
// jet:op distinct_string
private fun distinct_string(xs: List<Any?>): List<Any?> = unique(xs)

// jet:op avg_int
private fun avg_int(xs: List<Any?>): Double = sum_int(nonEmpty(xs, "avg()")).toDouble() / xs.size
// jet:op avg_double
private fun avg_double(xs: List<Any?>): Double = sum_double(nonEmpty(xs, "avg()")) / xs.size

// jet:op min_list_int
private fun min_list_int(xs: List<Any?>): Long = nonEmpty(xs, "min()").minOf { it as Long }
// jet:op min_list_double
private fun min_list_double(xs: List<Any?>): Double = smallest(xs, "min()", 1)
// jet:op max_list_int
private fun max_list_int(xs: List<Any?>): Long = nonEmpty(xs, "max()").maxOf { it as Long }
// jet:op max_list_double
private fun max_list_double(xs: List<Any?>): Double = smallest(xs, "max()", -1)

// jet:op join
private fun join(xs: List<Any?>, sep: String, work: Work): String {
    work.spend(xs.size * Work.of(sep))
    return xs.joinToString(sep)
}

// ---------------------------------------------------------------- strings
// Positions and lengths count Unicode code points, not UTF-16 units.

private fun isPair(s: String, i: Int): Boolean = s[i].isHighSurrogate() && i + 1 < s.length && s[i + 1].isLowSurrogate()

/** The code points of s, each as a string. */
private fun chars(s: String): List<String> {
    val out = ArrayList<String>(s.length)
    var i = 0
    while (i < s.length) {
        val n = if (isPair(s, i)) 2 else 1
        out.add(s.substring(i, i + n))
        i += n
    }
    return out
}

private fun codePoints(s: String, end: Int): Long = s.codePointCount(0, end).toLong()

private fun isSpace(c: Char): Boolean = c == ' ' || c in '\t'..'\r'  // \t \n \v \f \r

private inline fun mapChars(s: String, f: (Char) -> Char): String {
    val out = CharArray(s.length)
    for (i in s.indices) out[i] = f(s[i])
    return String(out)
}

// jet:op length
private fun length(s: String): Long = codePoints(s, s.length)
// jet:op upper
private fun upper(s: String): String = mapChars(s) { if (it in 'a'..'z') it - 32 else it }  // ASCII only, like every runtime
// jet:op lower
private fun lower(s: String): String = mapChars(s) { if (it in 'A'..'Z') it + 32 else it }
// jet:op trim
private fun trim(s: String): String = s.trim { isSpace(it) }
/** Counts looking for a text in s, on top of reading both. */
private fun search(s: String, part: String, work: Work) = work.spend(Work.of(s) * Work.of(part))

// jet:op contains
private fun contains(s: String, part: String, work: Work): Boolean {
    search(s, part, work)
    return s.contains(part)
}
// jet:op starts_with
private fun starts_with(s: String, prefix: String): Boolean = s.startsWith(prefix)
// jet:op ends_with
private fun ends_with(s: String, suffix: String): Boolean = s.endsWith(suffix)
// jet:op index_of
private fun index_of(s: String, part: String, work: Work): Long {
    search(s, part, work)
    val i = s.indexOf(part)
    return if (i < 0) -1 else codePoints(s, i)
}

// jet:op substring_from
private fun substring_from(s: String, start: Long): String = substring(s, start, length(s))

// jet:op substring
private fun substring(s: String, start: Long, end: Long): String {
    val n = length(s)
    if (start < 0 || end > n || start > end) fail(Msg.substring_range(start, end, n))
    val from = s.offsetByCodePoints(0, start.toInt())
    return s.substring(from, s.offsetByCodePoints(from, (end - start).toInt()))
}

// jet:op replace
private fun replace(s: String, from: String, to: String, work: Work): String {
    if (from.isEmpty()) fail(Msg.empty_search())
    search(s, from, work)
    val each = 1 + Work.of(to)
    var i = s.indexOf(from)
    while (i >= 0) {
        work.spend(each)
        i = s.indexOf(from, i + from.length)
    }
    return s.replace(from, to)
}

// jet:op split
private fun split(s: String, sep: String, work: Work): List<Any?> {
    search(s, sep, work)
    return work.items(if (sep.isEmpty()) chars(s) else s.split(sep))
}

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.
// java.time needs Android 8 (API 26), so it is not used here.

private const val DAY = 86400L
private const val MIN_TIME = -62167219200L  // 0000-01-01T00:00:00Z
private const val MAX_TIME = 253402300799L  // 9999-12-31T23:59:59Z

private class Civil(val y: Long, val m: Long, val d: Long)

private fun floorDiv(a: Long, b: Long): Long = a.floorDiv(b)
private fun floorMod(a: Long, b: Long): Long = a.mod(b)
private fun isLeap(y: Long): Boolean = y % 4 == 0L && (y % 100 != 0L || y % 400 == 0L)
private fun monthDays(y: Long, m: Long): Long = when (m) {
    2L -> if (isLeap(y)) 29 else 28
    4L, 6L, 9L, 11L -> 30
    else -> 31
}

private fun daysFromCivil(year: Long, m: Long, d: Long): Long {
    val y = if (m <= 2) year - 1 else year
    val era = floorDiv(y, 400)
    val yoe = y - era * 400
    val doy = (153 * (m + (if (m > 2) -3 else 9)) + 2) / 5 + d - 1
    val doe = yoe * 365 + yoe / 4 - yoe / 100 + doy
    return era * 146097 + doe - 719468
}

private fun civil(t: Long, what: String): Civil {
    if (t < MIN_TIME || t > MAX_TIME) fail(Msg.time_range(what, t))
    val z = floorDiv(t, DAY) + 719468
    val era = floorDiv(z, 146097)
    val doe = z - era * 146097
    val yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365
    val doy = doe - (365 * yoe + yoe / 4 - yoe / 100)
    val mp = (5 * doy + 2) / 153
    val m = if (mp < 10) mp + 3 else mp - 9
    return Civil(yoe + era * 400 + (if (m <= 2) 1 else 0), m, doy - (153 * mp + 2) / 5 + 1)
}

private val iso = Regex(
    "([0-9]{4})-([0-9]{2})-([0-9]{2})(?:[T ]([0-9]{2}):([0-9]{2})(?::([0-9]{2})(?:\\.[0-9]+)?)?(Z|[+-][0-9]{2}:[0-9]{2})?)?")

private fun pad(n: Long, width: Int): String = n.toString().padStart(width, '0')

// jet:op time_of_string
private fun time_of_string(s: String): Long {
    fun bad(): Nothing = fail(Msg.invalid_time(s))
    val m = iso.matchEntire(s) ?: bad()
    fun part(i: Int): Long = m.groupValues[i].ifEmpty { "0" }.toLong()
    val y = part(1)
    val mo = part(2)
    val d = part(3)
    val h = part(4)
    val mi = part(5)
    val sec = part(6)
    if (mo !in 1..12 || d < 1 || d > monthDays(y, mo) || h > 23 || mi > 59 || sec > 59) bad()
    var offset = 0L
    val zone = m.groupValues[7]
    if (zone.isNotEmpty() && zone != "Z") {
        val oh = zone.substring(1, 3).toLong()
        val om = zone.substring(4, 6).toLong()
        if (oh > 23 || om > 59) bad()
        offset = (if (zone[0] == '-') -1 else 1) * (oh * 3600 + om * 60)
    }
    return daysFromCivil(y, mo, d) * DAY + h * 3600 + mi * 60 + sec - offset
}

// jet:op date_of_time
private fun date_of_time(t: Long): String = civil(t, "date()").let { "${pad(it.y, 4)}-${pad(it.m, 2)}-${pad(it.d, 2)}" }

// jet:op datetime_of_time
private fun datetime_of_time(t: Long): String =
    "${date_of_time(t)}T${pad(hour(t), 2)}:${pad(minute(t), 2)}:${pad(second(t), 2)}Z"

// jet:op year
private fun year(t: Long): Long = civil(t, "year()").y
// jet:op month
private fun month(t: Long): Long = civil(t, "month()").m
// jet:op day
private fun day(t: Long): Long = civil(t, "day()").d
// jet:op hour
private fun hour(t: Long): Long = floorMod(t, DAY) / 3600
// jet:op minute
private fun minute(t: Long): Long = floorMod(t, 3600) / 60
// jet:op second
private fun second(t: Long): Long = floorMod(t, 60)
// jet:op weekday
private fun weekday(t: Long): Long = floorMod(floorDiv(t, DAY) + 3, 7) + 1  // 1970-01-01 was a Thursday
// jet:op add_days
private fun add_days(t: Long, n: Long): Long = add_int(t, mul_int(n, DAY))

// jet:op add_months
private fun add_months(t: Long, n: Long): Long {
    val c = civil(t, "add_months()")
    // Beyond 10000 years either way the result is out of range; checking first avoids an overflow below.
    if (n < -120000 || n > 120000) fail(Msg.add_months_range())
    val total = c.y * 12 + (c.m - 1) + n
    val y = floorDiv(total, 12)
    val m = floorMod(total, 12) + 1
    if (y < 0 || y > 9999) fail(Msg.add_months_range())
    return daysFromCivil(y, m, minOf(c.d, monthDays(y, m))) * DAY + floorMod(t, DAY)
}

// jet:op days_between
private fun days_between(a: Long, b: Long): Long = floorDiv(b, DAY) - floorDiv(a, DAY)

// ---------------------------------------------------------------- json

private fun kind(j: Any?): String = when (j) {
    null -> "null"
    is Boolean -> "boolean"
    is Number -> "number"
    is String -> "string"
    is List<*> -> "array"
    else -> "object"
}

// jet:op json_at
private fun json_at(j: Any?, i: Long): Any? {
    if (j == null) failMissing(Msg.json_index_null(i))
    if (j !is List<*>) fail(Msg.json_index_type(i, kind(j)))
    if (i < 0 || i >= j.size) failMissing(Msg.index_out_of_range(i, j.size))
    return j[i.toInt()]
}

// jet:op json_key
private fun json_key(j: Any?, k: String): Any? {
    if (j == null) failMissing(Msg.json_member_null(k))
    if (j !is Map<*, *>) fail(Msg.json_member_type(k, kind(j)))
    return j[k] ?: if (j.containsKey(k)) null else failMissing(Msg.json_no_key(k))
}

// jet:op size_json
private fun size_json(j: Any?): Long = when (j) {
    is List<*> -> j.size.toLong()
    is Map<*, *> -> j.size.toLong()
    else -> fail(Msg.json_size_type(kind(j)))
}

// jet:op json_get
private fun json_get(j: Any?, k: String): Any? = (j as? Map<*, *> ?: fail(Msg.json_get_type(k, kind(j))))[k]

// jet:op json_has
private fun json_has(j: Any?, k: String): Boolean = j is Map<*, *> && j.containsKey(k)

// jet:op json_keys
private fun json_keys(j: Any?, work: Work): List<Any?> =
    work.texts((j as? Map<*, *> ?: fail(Msg.json_keys_type(kind(j)))).keys.toList()).sortedWith(::compareKeys)

// jet:op json_is_null
private fun json_is_null(j: Any?): Boolean = j == null

// jet:op json_as_bool
private fun json_as_bool(j: Any?): Boolean = j as? Boolean ?: fail(Msg.json_conversion("as_bool", kind(j)))

// jet:op json_as_int
private fun json_as_int(j: Any?): Long = when {
    j is Long -> j
    j is Double && isWholeInt(j) -> j.toLong()  // whole numbers such as 3.0
    else -> fail(Msg.json_conversion("as_int", if (j is Double) numberText(j) else kind(j)))
}

// jet:op json_as_double
private fun json_as_double(j: Any?): Double = (j as? Number ?: fail(Msg.json_conversion("as_double", kind(j)))).toDouble()

// jet:op json_as_string
private fun json_as_string(j: Any?, work: Work): String =
    work.text(j as? String ?: fail(Msg.json_conversion("as_string", kind(j))))

// jet:op json_as_list
private fun json_as_list(j: Any?, work: Work): List<Any?> =
    work.items(j as? List<Any?> ?: fail(Msg.json_conversion("as_list", kind(j))))

// ---------------------------------------------------------------- ?? (fallback)

/** The left json value, or null if it is null or missing (JetMissing from a json access). */
private fun present(left: () -> Any?): Any? = try {
    left()
} catch (_: JetMissing) {
    null
}

// jet:op coalesce_json
private fun coalesce_json(left: () -> Any?, right: () -> Any?): Any? = present(left) ?: right()
// jet:op coalesce_bool
private fun coalesce_bool(left: () -> Any?, right: () -> Boolean): Boolean = present(left)?.let { json_as_bool(it) } ?: right()
// jet:op coalesce_int
private fun coalesce_int(left: () -> Any?, right: () -> Long): Long = present(left)?.let { json_as_int(it) } ?: right()
// jet:op coalesce_double
private fun coalesce_double(left: () -> Any?, right: () -> Double): Double = present(left)?.let { json_as_double(it) } ?: right()
// jet:op coalesce_string
private fun coalesce_string(left: () -> Any?, right: () -> String, work: Work): String =
    present(left)?.let { json_as_string(it, work) } ?: work.text(right())

// ---------------------------------------------------------------- math

/** A double that must become an int: finite and within the exact int range. */
private fun toInt(d: Double, what: String): Long {
    if (!isFinite(d) || abs(d) > MAX_EXACT) fail(Msg.int_range(what, numberText(d)))
    return d.toLong()
}

/** Rounds half away from zero: round(2.5) = 3, round(-2.5) = -3. */
private fun roundHalfAway(x: Double): Double {
    if (!isFinite(x)) return x
    val t = truncate(x)
    return if (abs(x - t) >= 0.5) t + (if (x < 0) -1 else 1) else t  // x - t is exact
}

private fun min2(a: Double, b: Double): Double = if (a.isNaN() || b.isNaN()) Double.NaN else if (b < a) b else a
private fun max2(a: Double, b: Double): Double = if (a.isNaN() || b.isNaN()) Double.NaN else if (b > a) b else a

// jet:op abs_int
private fun abs_int(a: Long): Long = if (a < 0) neg_int(a) else a
// jet:op abs_double
private fun abs_double(a: Double): Double = abs(a)

// jet:op min_int
private fun min_int(a: Long, b: Long): Long = minOf(a, b)
// jet:op min_double
private fun min_double(a: Double, b: Double): Double = min2(a, b)
// jet:op max_int
private fun max_int(a: Long, b: Long): Long = maxOf(a, b)
// jet:op max_double
private fun max_double(a: Double, b: Double): Double = max2(a, b)

// jet:op clamp_int
private fun clamp_int(x: Long, lo: Long, hi: Long): Long {
    if (lo > hi) fail(Msg.clamp_range(lo, hi))
    return minOf(maxOf(x, lo), hi)
}

// jet:op clamp_double
private fun clamp_double(x: Double, lo: Double, hi: Double): Double {
    if (lo > hi) fail(Msg.clamp_range(numberText(lo), numberText(hi)))
    return min2(max2(x, lo), hi)
}

// jet:op floor_to_int
private fun floor_to_int(x: Double): Long = toInt(floor(x), "floor")
// jet:op ceil_to_int
private fun ceil_to_int(x: Double): Long = toInt(ceil(x), "ceil")
// jet:op round_to_int
private fun round_to_int(x: Double): Long = toInt(roundHalfAway(x), "round")

private val powersOfTen = doubleArrayOf(1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15)

// jet:op round_digits
private fun round_digits(x: Double, n: Long): Double {
    if (n < -15 || n > 15) fail(Msg.round_places(n))
    val f = powersOfTen[abs(n.toInt())]
    val r = if (n >= 0) roundHalfAway(x * f) / f else roundHalfAway(x / f) * f
    return if (r == 0.0) 0.0 else r
}

// jet:op pow_int
private fun pow_int(a: Long, b: Long): Long {
    if (b < 0) fail(Msg.pow_exponent(b, a))
    var r = 1L
    var square = a
    var e = b
    while (e > 0) {
        if (e % 2 == 1L) r = mul_int(r, square)
        if (e > 1) square = mul_int(square, square)
        e /= 2
    }
    return r
}

// jet:op pow_double
private fun pow_double(a: Double, b: Double): Double = a.pow(b)  // the same special cases as JavaScript

// jet:op sqrt_double
private fun sqrt_double(a: Double): Double {
    if (a < 0) fail(Msg.sqrt_negative(numberText(a)))
    return sqrt(a)
}

// ---------------------------------------------------------------- conversions

private val intText = Regex("[+-]?[0-9]+")
private val doubleText = Regex("[+-]?([0-9]+\\.?[0-9]*|\\.[0-9]+)([eE][+-]?[0-9]+)?")

// jet:op int_of_int
private fun int_of_int(a: Long): Long = a
// jet:op int_of_double
private fun int_of_double(d: Double): Long = toInt(truncate(d), "int")

// jet:op int_of_string
private fun int_of_string(s: String): Long {
    if (!intText.matches(s)) fail(Msg.not_an_integer(s))
    val v = s.toLongOrNull()
    if (v == null || v < -MAX_EXACT || v > MAX_EXACT) fail(Msg.integer_text_range(s))
    return v
}

// jet:op double_of_double
private fun double_of_double(d: Double): Double = d

// jet:op double_of_string
private fun double_of_string(s: String): Double {
    if (!doubleText.matches(s)) fail(Msg.not_a_number(s))
    val v = s.toDouble()
    if (!isFinite(v)) fail(Msg.number_text_range(s))
    return v
}

// jet:op string_of_bool
private fun string_of_bool(b: Boolean): String = b.toString()
// jet:op string_of_int
private fun string_of_int(i: Long): String = i.toString()

// jet:op string_of_double
private fun string_of_double(d: Double): String {
    if (!isFinite(d)) fail(Msg.string_not_finite(numberText(d)))
    return numberText(d)
}

// jet:op string_of_string
private fun string_of_string(s: String): String = s
// jet:ide-only:begin
}
// jet:ide-only:end
