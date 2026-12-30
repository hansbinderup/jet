// Runs the conformance suite against the generated Kotlin runtime, from the repository root.
//
//     gradle -p conformance/kotlin run ["--args=[filter] [--write-bytecode DIR] [--target PRESET]"]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
// --threads N [--seconds S] runs the cases from N threads at once: see "Threads" in conformance/README.md.
import io.github.hansbinderup.jet.JetBytecode
import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetFunctions
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProblem
import io.github.hansbinderup.jet.JetProgram
import io.github.hansbinderup.jet.JetRuntimeException
import io.github.hansbinderup.jet.JetTarget
import java.io.File
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.concurrent.CyclicBarrier
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong
import kotlin.concurrent.thread
import kotlin.system.exitProcess

typealias Json = Map<String, Any?>

@Suppress("UNCHECKED_CAST")
fun obj(v: Any?): Json = v as Json

const val FETCH_URL = "https://api.example/items"
const val FETCH_RESPONSE =
    """{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}"""

// Test host functions; see conformance/README.md.
val testFunctions: Map<String, Pair<String, (List<Any?>) -> Any?>> = mapOf(
    "matches" to ("string, string -> bool" to { a -> Regex(a[1] as String).containsMatchIn(a[0] as String) }),
    "limit" to ("double, double, double -> double" to { a -> minOf(maxOf(a[0] as Double, a[1] as Double), a[2] as Double) }),
    "total_qty" to ("list<Item> -> int" to { a -> (a[0] as List<*>).sumOf { obj(it)["qty"] as Long } }),
    "point" to ("int, int -> Point" to { a -> mapOf("x" to a[0], "y" to a[1]) }),
    "bad_result" to ("int -> int" to { _ -> "oops" }),
    "boom" to ("int -> int" to { _ -> error("boom") }),
    "fetch" to ("string -> json" to { a -> if (a[0] == FETCH_URL) JetJson.parse(FETCH_RESPONSE) else mapOf("error" to "not found") }),
    "count_keys" to ("json -> int" to { a ->
        when (val v = a[0]) {
            is Map<*, *> -> v.size
            is List<*> -> v.size
            else -> error("not a container")
        }
    }),
)

/** Deep equality where numbers compare by value (3 == 3.0). */
fun same(a: Any?, b: Any?): Boolean = when {
    a is Number && b is Number -> a.toDouble() == b.toDouble()
    a is List<*> && b is List<*> -> a.size == b.size && a.indices.all { same(a[it], b[it]) }
    a is Map<*, *> && b is Map<*, *> -> a.keys == b.keys && a.keys.all { same(a[it], b[it]) }
    else -> a == b
}

/** validate() must agree with loading: no problems for a good program, the listed ones otherwise. */
fun checkProblems(suite: Json, problems: List<JetProblem>): String? {
    val want = suite["problems"] as List<*>?
    if (want != null) {
        if (problems.size != want.size) return "expected ${want.size} problems, got $problems"
        want.zip(problems).forEachIndexed { i, (w, got) ->
            val given = mapOf("code" to got.code, "path" to got.path, "line" to got.line, "column" to got.column, "hint" to got.hint)
            for ((key, v) in given) if (!same(obj(w)[key], v)) return "problem $i: expected $key ${obj(w)[key]}, got $got"
            if ((obj(w)["message"] as String? ?: "") !in got.message) return "problem $i: expected message containing '${obj(w)["message"]}', got $got"
        }
        return null
    }
    val text = suite["compile_error"] as String?
    if (text != null) {
        return if (problems.any { text in "${it.path}: ${it.message}" }) null else "expected a problem containing '$text', got $problems"
    }
    return if (problems.isEmpty()) null else "expected no problems, got $problems"
}

/** A JetException must carry the same problems as validate(), and be the first of them. */
fun checkError(e: JetException, problems: List<JetProblem>): String? {
    val want = problems.firstOrNull() ?: return "JetException: ${e.message}"
    if (listOf(e.code, e.path, e.line, e.column, e.hint) != listOf(want.code, want.path, want.line, want.column, want.hint) || !e.message.endsWith(want.message))
        return "expected the first problem, $want, got ${e.code}: ${e.message}"
    return if (e.problems == problems) null else "expected the problems $problems, got ${e.problems}"
}

/** The names a program gives must be the ones it declares, in order. */
fun checkNames(program: JetProgram, rules: Json): String? {
    val want = obj(rules["inputs"] ?: emptyMap<String, Any?>()).keys.toList() to rules["outputs"]
    val got = program.inputNames to program.outputNames
    return if (got == want) null else "expected the names $want, got $got"
}

var passed = 0
val failures = ArrayList<String>()

fun check(where: String, problem: String?) {
    if (problem == null) passed++ else failures.add("$where: $problem")
}

var bytecodeDir: File? = null
var target = JetTarget.FULL
var compiled = 0
var notCompiled = 0

fun writeBytecode(dir: File, file: String, source: String, functions: JetFunctions) {
    try {
        File(dir, file.removeSuffix(".json") + ".jetb").writeBytes(JetBytecode.toBytecode(source, functions, target))
        compiled++
    } catch (e: JetException) {
        if (e.code == "unsupported") notCompiled++ else check("$file: toBytecode", "${e.code}: ${e.message}")
    }
}

/** Every host function a suite's program calls. */
fun suiteFunctions(suite: Json): JetFunctions {
    val functions = JetFunctions()
    for (name in (suite["functions"] as List<*>? ?: emptyList<Any>()).map { it as String }) {
        val (sig, body) = testFunctions.getValue(name)
        functions.add(name, sig, body)
    }
    for ((name, f) in suite["fixed_functions"]?.let { obj(it) } ?: emptyMap()) functions.add(name, obj(f)["sig"] as String) { obj(f)["returns"] }
    return functions
}

/** A suite's program as text. "source" is raw text, for invalid JSON. */
fun suiteSource(suite: Json): String = suite["source"] as String? ?: JetJson.stringify(suite["program"])

/** Runs one case with its inputs as values and as JSON text ("inputs_text" has only the text); gives what is wrong with each, or null. */
fun runCase(program: JetProgram, case: Json): List<Pair<String, String?>> {
    val wantError = case["error"] == true
    val text = case["inputs_text"] as String?
    return listOfNotNull(
        if (text == null) "values" to { program.evaluate(obj(case["inputs"])) } else null,
        "text" to { program.evaluate(text ?: JetJson.stringify(case["inputs"])) },
    ).map { (how, run) ->
        how to try {
            val out = run()
            when {
                wantError -> "expected an error, got $out"
                !same(out, case["outputs"]) -> "expected ${case["outputs"]}, got $out"
                else -> null
            }
        } catch (e: JetRuntimeException) {
            if (wantError) null else "threw JetRuntimeException: ${e.message}"
        } catch (e: Throwable) {  // any other exception is a runtime bug
            "threw $e"
        }
    }
}

/**
 * --threads: every thread loads every program and runs every case, on programs that all threads share.
 * A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
 */
fun runThreads(files: List<File>, threads: Int, seconds: Double): Boolean {
    class Suite(val file: String, val suite: Json) {
        val functions = suiteFunctions(suite)
        val source = suiteSource(suite)
        val cases = (suite["cases"] as List<*>? ?: emptyList<Any>()).map { obj(it) }
    }
    val suites = files.map { Suite(it.name, obj(JetJson.parse(it.readText()))) }
    val programs = ConcurrentHashMap<String, JetProgram>()
    val wrong = ConcurrentLinkedQueue<String>()
    val stop = AtomicBoolean()
    val loads = AtomicLong()
    val evaluations = AtomicLong()
    fun report(file: String, problem: String?) {
        if (problem == null) return
        wrong.add("$file: $problem")
        if (wrong.size >= 20) stop.set(true)
    }
    fun load(s: Suite) {
        val problems = JetProgram.validate(s.source, s.functions)
        report(s.file, checkProblems(s.suite, problems))
        try {
            programs[s.file] = JetProgram(s.source, s.functions)
        } catch (e: JetException) {
            report(s.file, checkError(e, problems))
        }
        try {
            JetBytecode.toBytecode(s.source, s.functions, JetTarget.FULL)
        } catch (e: JetException) {
            if (problems.isEmpty() && e.code != "unsupported") report(s.file, "toBytecode: ${e.message}")
        }
        loads.incrementAndGet()
    }
    fun evaluate(s: Suite) {
        val program = programs[s.file] ?: return
        for (case in s.cases) for ((_, problem) in runCase(program, case)) {
            report(s.file, problem)
            evaluations.incrementAndGet()
        }
    }
    val start = CyclicBarrier(threads)
    List(threads) { i ->
        thread {
            try {
                start.await()
                // Together and in the same order, so that the first use of everything happens on many threads.
                for (s in suites) {
                    if (stop.get()) break
                    load(s)
                    evaluate(s)
                }
                val end = System.nanoTime() + (seconds * 1e9).toLong()
                var n = i
                while (!stop.get() && System.nanoTime() < end) {
                    val s = suites[n % suites.size]
                    if (n % 50 == 0) load(s)
                    evaluate(s)
                    n++
                }
            } catch (e: Throwable) {  // any other exception is a runtime bug
                report("a thread", e.stackTraceToString())
            }
        }
    }.forEach { it.join() }
    for (f in wrong) println("FAIL $f")
    println("kotlin: $threads threads, $loads loads, $evaluations evaluations, ${wrong.size} failed")
    return wrong.isEmpty()
}

/** Loads a suite's program and runs its cases. */
fun runSuite(file: String, suite: Json) {
    val functions = suiteFunctions(suite)
    val source = suiteSource(suite)
    for (f in (suite["bad_functions"] as List<*>? ?: emptyList<Any>()).map { obj(it) }) {
        val name = f["name"] as String
        val want = "function '$name': ${f["error"]}"
        var loading = false
        val got = try {
            val bad = JetFunctions().add(name, f["sig"] as String) { null }
            loading = true
            JetProgram(source, bad)
            "loaded"
        } catch (e: JetException) {
            if (e.code == "invalid_function" && want in e.message && loading == (f["when_loading"] ?: false) && e.problems.single().message == e.message) null
            else "got ${e.code}, ${e.message} (${if (loading) "loading" else "registering"})"
        }
        check("$file: $want", got)
    }
    val problems = JetProgram.validate(source, functions)
    val wrong = checkProblems(suite, problems)
        ?: if ("source" in suite) null else checkProblems(suite, JetProgram.validate(obj(suite["program"]), functions))
    if (wrong != null) return check("$file: validate", wrong)

    val program = try {
        JetProgram(source, functions)
    } catch (e: JetException) {
        return check("$file: load", checkError(e, problems))
    }
    if (problems.isNotEmpty()) return check(file, "expected a load error, ${problems[0].message}")
    check("$file: names", checkNames(program, obj(suite["program"])))
    if (obj(suite["program"])["jet"] != JetProgram.VERSION) check(file, "VERSION is ${JetProgram.VERSION}")
    bytecodeDir?.let { writeBytecode(it, file, source, functions) }
    // A program that is already parsed loads the same.
    if ("source" !in suite) JetProgram(obj(suite["program"]), functions)

    for (c in suite["cases"] as List<*>)
        for ((how, problem) in runCase(program, obj(c))) check("$file [${obj(c)["name"]}] ($how)", problem)
}

fun main(argv: Array<String>) {
    val args = argv.toMutableList()
    fun flag(name: String): String? {
        val i = args.indexOf(name)
        if (i < 0 || i + 1 >= args.size) return null
        args.removeAt(i)
        return args.removeAt(i)
    }
    bytecodeDir = flag("--write-bytecode")?.let { File(it).apply { mkdirs() } }
    target = when (val t = flag("--target") ?: "full") {
        "full" -> JetTarget.FULL
        "numeric" -> JetTarget.NUMERIC
        "minimal" -> JetTarget.MINIMAL
        else -> error("--target: expected full, numeric or minimal, got $t")
    }
    val threads = flag("--threads")?.toInt()
    val seconds = flag("--seconds")?.toDouble() ?: 10.0
    val filter = args.firstOrNull() ?: ""
    val files = File("conformance/cases").listFiles()!!.filter { it.extension == "json" && filter in it.name }.sorted()
    if (threads != null) exitProcess(if (runThreads(files, threads, seconds)) 0 else 1)
    for (file in files)
        runSuite(file.name, obj(JetJson.parse(file.readText())))
    // A target of the app's own: a preset with changes.
    val noStrings = JetTarget.FULL.toBuilder().apply { strings = false }.build()
    check("targets", try {
        JetBytecode.toBytecode("""{"jet": "1", "steps": {"a": "'x'"}, "outputs": ["a"]}""", target = noStrings)
        "a target without strings compiled a string"
    } catch (e: JetException) {
        if (e.code == "unsupported" && e.problems.single().message == e.message) null else "got $e"
    })
    check("targets", if (noStrings != JetTarget.FULL && noStrings.toBuilder().build() == noStrings) null else "a copy differs")
    for (f in failures) println("FAIL $f")
    println("kotlin: $passed passed, ${failures.size} failed")
    bytecodeDir?.let { println("bytecode: $compiled programs compiled to $it, $notCompiled not supported by micro-jet") }
    if (failures.isNotEmpty()) exitProcess(1)
}
