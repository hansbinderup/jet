// Shared helpers for the Kotlin runtime. Spliced into Jet.kt by the generator.
// jet:ide-only:begin
package io.github.hansbinderup.jet

import java.math.BigDecimal
import java.math.MathContext
import java.math.RoundingMode
import kotlin.math.abs
import kotlin.math.floor
// jet:ide-only:end

/** Evaluation failed (invalid input, division by zero, index out of range, a host function threw, ...). */
public open class JetRuntimeException @JvmOverloads constructor(message: String, cause: Throwable? = null) :
    RuntimeException(message, cause)

/** Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it. */
internal class JetMissing(message: String) : JetRuntimeException(message)

internal fun fail(message: String): Nothing = throw JetRuntimeException(message)

internal fun failMissing(message: String): Nothing = throw JetMissing(message)

private const val WORK_TEXT = @@WORK_TEXT@@  // characters that count as one

/** What an evaluation may still do (SPEC.md, "Work"), and what is counted for each kind of thing. */
internal class Work(private val limit: Long) {
    private var left = limit

    fun spend(n: Long) {
        left -= n
        if (left < 0) fail(Msg.too_much_work(limit))
    }

    // Each counts an operator's argument and returns it.
    fun text(s: String): String {
        if (s.length >= WORK_TEXT) spend(of(s))
        return s
    }
    fun <T> items(xs: List<T>): List<T> {
        spend(xs.size.toLong())
        return xs
    }
    fun texts(xs: List<Any?>): List<Any?> {
        for (x in items(xs)) text(x as String)
        return xs
    }

    companion object {
        /** What a text counts. */
        fun of(s: String): Long = if (s.length < WORK_TEXT) 0 else (s.codePointCount(0, s.length) / WORK_TEXT).toLong()
    }
}

/** Compares by Unicode code point (not UTF-16 unit), as the spec requires. */
internal fun compareStrings(a: String, b: String): Int {
    for (i in 0 until minOf(a.length, b.length)) {
        val x = a[i]
        val y = b[i]
        if (x == y) continue
        // Surrogates (U+D800-DFFF) encode code points above U+FFFF, so they sort after U+E000-FFFF.
        if (x.isSurrogate() != y.isSurrogate()) return if (x.isSurrogate()) 1 else -1
        return x.compareTo(y)
    }
    return a.length.compareTo(b.length)
}

internal fun isFinite(d: Double): Boolean = !d.isNaN() && !d.isInfinite()

/** A double holding a whole number that fits in a 64-bit int. Not -2^63, which is also what -2^63 - 1 is rounded to. */
internal fun isWholeInt(d: Double): Boolean = isFinite(d) && floor(d) == d && d > -9223372036854775808.0 && d < 9223372036854775808.0

/** The shortest text that reads back exactly, formatted like JavaScript (3.0 -> "3", 1e21 -> "1e+21"). */
internal fun numberText(d: Double): String {
    if (d.isNaN()) return "NaN"
    if (d.isInfinite()) return if (d > 0) "Infinity" else "-Infinity"
    if (floor(d) == d && abs(d) < 1e15) return d.toLong().toString()
    val sign = if (d < 0) "-" else ""
    val shortest = shortestDecimal(abs(d))
    val all = shortest.unscaledValue().toString()
    val n = all.length - shortest.scale()  // value = 0.digits * 10^n
    val digits = all.trimEnd('0')
    val k = digits.length
    return sign + when {
        n in k..21 -> digits + "0".repeat(n - k)
        n in 1..21 -> digits.substring(0, n) + "." + digits.substring(n)
        n in -5..0 -> "0." + "0".repeat(-n) + digits
        else -> {
            val e = n - 1
            digits.substring(0, 1) + (if (k > 1) "." + digits.substring(1) else "") + (if (e >= 0) "e+" else "e-") + abs(e)
        }
    }
}

/**
 * The decimal with the fewest digits that reads back as d, and the closest to d of those.
 * Double.toString is not always that short: before Java 19, and on Android, 2.0E-3 and the like have bugs.
 */
private fun shortestDecimal(d: Double): BigDecimal {
    val exact = BigDecimal(d)
    fun withDigits(k: Int): BigDecimal? =
        listOf(RoundingMode.HALF_EVEN, RoundingMode.DOWN, RoundingMode.UP)  // of two equally close ones, the even one
            .map { exact.round(MathContext(k, it)) }
            .filter { it.toDouble() == d }
            .minByOrNull { (it - exact).abs() }
    var k = d.toString().substringBefore('E').count { it != '.' }.coerceIn(1, 17)
    var best = withDigits(k)
    while (best == null && k < 17) best = withDigits(++k)  // 17 digits are always enough
    while (k > 1) best = withDigits(--k) ?: break
    return best ?: exact
}
