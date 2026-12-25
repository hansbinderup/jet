// Runs the conformance suite against the generated Kotlin runtime, from the repository root.
//
//     gradle -p conformance/kotlin run ["--args=[filter] [--write-bytecode DIR] [--target PRESET]"]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
import io.github.hansbinderup.jet.JetBytecode
import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetFunction
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProblem
import io.github.hansbinderup.jet.JetProgram
import io.github.hansbinderup.jet.JetRuntimeException
import io.github.hansbinderup.jet.JetTarget
import java.io.File
import kotlin.system.exitProcess

typealias Json = Map<String, Any?>

@Suppress("UNCHECKED_CAST")
fun obj(v: Any?): Json = v as Json

const val FETCH_URL = "https://api.example/items"
const val FETCH_RESPONSE =
    """{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}"""

// Test host functions; see conformance/README.md.
val testFunctions = mapOf(
    "matches" to JetFunction("string, string -> bool") { a -> Regex(a[1] as String).containsMatchIn(a[0] as String) },
    "limit" to JetFunction("double, double, double -> double") { a -> minOf(maxOf(a[0] as Double, a[1] as Double), a[2] as Double) },
    "total_qty" to JetFunction("list<Item> -> int") { a -> (a[0] as List<*>).sumOf { obj(it)["qty"] as Long } },
    "point" to JetFunction("int, int -> Point") { a -> mapOf("x" to a[0], "y" to a[1]) },
    "bad_result" to JetFunction("int -> int") { "oops" },
    "boom" to JetFunction("int -> int") { error("boom") },
    "fetch" to JetFunction("string -> json") { a -> if (a[0] == FETCH_URL) JetJson.parse(FETCH_RESPONSE) else mapOf("error" to "not found") },
    "count_keys" to JetFunction("json -> int") { a ->
        when (val v = a[0]) {
            is Map<*, *> -> v.size
            is List<*> -> v.size
            else -> error("not a container")
        }
    },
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

fun writeBytecode(dir: File, file: String, source: String, functions: Map<String, JetFunction>) {
    try {
        File(dir, file.removeSuffix(".json") + ".jetb").writeBytes(JetBytecode.toBytecode(source, functions, target))
        compiled++
    } catch (e: JetException) {
        if (e.code == "unsupported") notCompiled++ else check("$file: toBytecode", "${e.code}: ${e.message}")
    }
}

/** Loads a suite's program and runs its cases. */
fun runSuite(file: String, suite: Json) {
    val functions = (suite["functions"] as List<*>? ?: emptyList<Any>()).associate { it as String to testFunctions.getValue(it) } +
        (suite["fixed_functions"]?.let { obj(it) } ?: emptyMap()).mapValues { (_, f) -> JetFunction(obj(f)["sig"] as String) { obj(f)["returns"] } }
    // "source": raw text, for invalid JSON
    val source = suite["source"] as String? ?: JetJson.stringify(suite["program"])
    for (f in (suite["bad_functions"] as List<*>? ?: emptyList<Any>()).map { obj(it) }) {
        val name = f["name"] as String
        val want = "function '$name': ${f["error"]}"
        val got = try {
            JetProgram(source, mapOf(name to JetFunction(f["sig"] as String) { null }))
            "loaded"
        } catch (e: JetException) {
            if (e.code == "invalid_function" && want in e.message) null else "got ${e.code}, ${e.message}"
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

    for (c in suite["cases"] as List<*>) {
        val case = obj(c)
        val wantError = case["error"] == true
        // Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
        val text = case["inputs_text"] as String?
        for ((how, run) in listOfNotNull(
            if (text == null) "values" to { program.evaluate(obj(case["inputs"])) } else null,
            "text" to { program.evaluate(text ?: JetJson.stringify(case["inputs"])) },
        )) {
            val problem = try {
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
            check("$file [${case["name"]}] ($how)", problem)
        }
    }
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
    val filter = args.firstOrNull() ?: ""
    for (file in File("conformance/cases").listFiles()!!.filter { it.extension == "json" && filter in it.name }.sorted())
        runSuite(file.name, obj(JetJson.parse(file.readText())))
    for (f in failures) println("FAIL $f")
    println("kotlin: $passed passed, ${failures.size} failed")
    bytecodeDir?.let { println("bytecode: $compiled programs compiled to $it, $notCompiled not supported by micro-jet") }
    if (failures.isNotEmpty()) exitProcess(1)
}
