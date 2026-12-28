// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the Kotlin runtime.
import io.github.hansbinderup.jet.JetFunction
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProblem
import io.github.hansbinderup.jet.JetProgram
import io.github.hansbinderup.jet.JetRuntimeException

val functions = mapOf(
    "limit" to JetFunction("double, double, double -> double") { a ->
        val (x, lo, hi) = a.map { it as Double }
        if (x < lo) lo else if (x > hi) hi else x
    },
    "count_keys" to JetFunction("json -> int") { a -> (a[0] as? Map<*, *>)?.size ?: (a[0] as? List<*>)?.size ?: 0 },
    "echo" to JetFunction("json -> json") { a -> a[0] },
    "bad_result" to JetFunction("int -> int") { "oops" },
    "boom" to JetFunction("int -> int") { error("boom") },
)

fun show(p: JetProblem): Map<String, Any?> =
    mapOf("code" to p.code, "message" to p.message, "path" to p.path, "line" to p.line, "column" to p.column, "hint" to p.hint)
        .filterValues { it != null }

fun run(program: String, inputs: String, maxWork: Long): Map<String, Any?> = try {
    val problems = JetProgram.validate(program, functions)
    if (problems.isNotEmpty()) mapOf("problems" to problems.map(::show))
    else mapOf("outputs" to JetProgram(program, functions, maxWork).evaluate(inputs))
} catch (e: JetRuntimeException) {
    mapOf("error" to e.message)
} catch (e: Throwable) {
    mapOf("crash" to e.stackTraceToString())
}

fun main() {
    val input = System.`in`.bufferedReader()
    val output = System.out.bufferedWriter()
    while (true) {
        val (program, inputs, maxWork) = (input.readLine() ?: break).split('\t')
        output.write(JetJson.stringify(run(program, inputs, maxWork.toLong())))
        output.write("\n")
        output.flush()
    }
}
