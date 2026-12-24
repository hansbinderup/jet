// Benchmarks the Kotlin runtime on bench/cases.
//
// Times "load" (JetProgram from the program text) and "evaluate" (evaluate on parsed inputs) as the
// median of several rounds, each long enough to be steady, after a warm-up so the JIT has settled.
// Memory is the exact bytes allocated by one more run (ThreadMXBean.getThreadAllocatedBytes).
import com.sun.management.ThreadMXBean
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProgram
import java.io.File
import java.lang.management.ManagementFactory
import kotlin.math.abs
import kotlin.math.max
import kotlin.system.exitProcess

@Suppress("UNCHECKED_CAST")
fun obj(v: Any?): Map<String, Any?> = v as Map<String, Any?>

/** Results go here, so the JIT can't drop the work. */
@Volatile
var sink: Any? = null

inline fun repeatFor(n: Long, f: () -> Any?): Long {
    val start = System.nanoTime()
    for (i in 0 until n) sink = f()
    return System.nanoTime() - start
}

/** Median nanoseconds per call over 7 rounds of at least 100 ms each, after 1 s of warm-up. */
fun timeNs(f: () -> Any?): Double {
    val start = System.nanoTime()
    while (System.nanoTime() - start < 1_000_000_000) sink = f()
    var n = 1L
    while (repeatFor(n, f) < 100_000_000) n *= 2
    return List(7) { repeatFor(n, f).toDouble() / n }.sorted()[3]
}

/** Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id". */
fun scaled(case: Map<String, Any?>): Map<String, Any?> {
    val scale = case["scale"]?.let { obj(it) } ?: return obj(case["inputs"])
    return obj(case["inputs"]) + scale.mapValues { (key, n) ->
        val src = obj(case["inputs"])[key] as List<*>
        List((n as Long).toInt()) { i ->
            val item = src[i % src.size]
            val id = (item as? Map<*, *>)?.get("id") as? Long
            if (id == null) item else obj(item) + ("id" to id + i / src.size * src.size)
        }
    }
}

/** Deep equality where numbers compare with a small relative tolerance. */
fun close(a: Any?, b: Any?): Boolean = when {
    a is Map<*, *> && b is Map<*, *> -> a.keys == b.keys && a.keys.all { close(a[it], b[it]) }
    a is List<*> && b is List<*> -> a.size == b.size && a.indices.all { close(a[it], b[it]) }
    a is Number && b is Number -> {
        val x = a.toDouble()
        val y = b.toDouble()
        x == y || abs(x - y) <= 1e-9 * max(abs(x), abs(y))
    }
    else -> a == b
}

fun main(argv: Array<String>) {
    val args = argv.toMutableList()
    val i = args.indexOf("--json")
    val jsonOut = if (i >= 0) args.removeAt(i).let { args.removeAt(i) } else null
    if (args.isEmpty()) {
        System.err.println("usage: BenchKt <cases dir> [--json out.json] [filter]")
        exitProcess(2)
    }
    val filter = args.getOrElse(1) { "" }
    val threads = ManagementFactory.getThreadMXBean() as ThreadMXBean
    fun allocated(): Long = threads.getThreadAllocatedBytes(Thread.currentThread().id)

    val results = ArrayList<Map<String, Any?>>()
    for (file in File(args[0]).listFiles()!!.filter { it.extension == "json" && filter in it.name }.sorted()) {
        val case = obj(JetJson.parse(file.readText()))
        val name = case["name"] as String
        val text = JetJson.stringify(case["program"])
        val inputs = scaled(case)
        val program = JetProgram(text)
        val got = program.evaluate(inputs)
        if (!close(got, case["outputs"])) {
            System.err.println("$name: outputs differ from the case file:\n  got  $got\n  want ${case["outputs"]}")
            exitProcess(1)
        }
        for ((phase, f) in listOf<Pair<String, () -> Any?>>("load" to { JetProgram(text) }, "evaluate" to { program.evaluate(inputs) })) {
            val ns = timeNs(f)
            val before = allocated()
            sink = f()
            val bytes = allocated() - before
            println("%-18s %-9s %12.1f µs  %10.1f KiB".format(name, phase, ns / 1e3, bytes / 1024.0))
            results.add(mapOf("case" to name, "phase" to phase, "ns" to ns, "bytes" to bytes))
        }
    }
    if (jsonOut != null) {
        val doc = mapOf("runtime" to "kotlin", "java" to System.getProperty("java.version"), "results" to results)
        File(jsonOut).writeText(JetJson.stringify(doc) + "\n")
    }
}
