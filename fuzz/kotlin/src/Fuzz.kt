// Jazzer harness for the Kotlin runtime, driven by libFuzzer. Checks the contract every runtime
// shares (fuzz/README.md):
//   1. JetProgram.validate never throws, whatever the bytes.
//   2. JetProgram(...) throws only JetException.
//   3. validate reports no problems exactly when JetProgram(...) succeeds.
//   4. evaluate throws only JetRuntimeException.
// It also compiles every rule that loads to micro-jet bytecode, which throws only JetException.
import io.github.hansbinderup.jet.JetBytecode
import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetFunction
import io.github.hansbinderup.jet.JetProgram
import io.github.hansbinderup.jet.JetRuntimeException

class FuzzBug(message: String, cause: Throwable? = null) : Error(message, cause)

object Fuzz {
    // The same host functions in every harness, so programs that call them load everywhere.
    private val functions = mapOf(
        "limit" to JetFunction("double, double, double -> double") { a -> minOf(maxOf(a[0] as Double, a[1] as Double), a[2] as Double) },
        "count_keys" to JetFunction("json -> int") { a -> (a[0] as? Map<*, *>)?.size ?: (a[0] as? List<*>)?.size ?: 0 },
        "bad_result" to JetFunction("int -> int") { "oops" },
        "boom" to JetFunction("int -> int") { error("boom") },
    )

    @JvmStatic
    fun fuzzerTestOneInput(data: ByteArray) {
        val nul = data.indexOf(0)
        val text = String(data, 0, if (nul < 0) data.size else nul)
        val inputs = if (nul < 0) "{}" else String(data, nul + 1, data.size - nul - 1)

        val problems = try {
            JetProgram.validate(text, functions)
        } catch (e: Throwable) {
            throw FuzzBug("validate threw", e)
        }
        val program = try {
            // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
            JetProgram(text, functions, maxWork = 100_000)
        } catch (e: JetException) {
            if (problems.isEmpty()) throw FuzzBug("loading failed but validate found no problems", e)
            return
        } catch (e: Throwable) {
            throw FuzzBug("loading threw something other than JetException", e)
        }
        if (problems.isNotEmpty()) throw FuzzBug("validate found problems but loading succeeded: ${problems[0]}")

        try {
            JetBytecode.toBytecode(text, functions)
        } catch (e: JetException) {
            if (e.code != "unsupported") throw FuzzBug("a rule that loads failed to compile with ${e.code}", e)
        } catch (e: Throwable) {
            throw FuzzBug("toBytecode threw something other than JetException", e)
        }
        try {
            program.evaluate(inputs)
        } catch (_: JetRuntimeException) {
        } catch (e: Throwable) {
            throw FuzzBug("evaluate threw something other than JetRuntimeException", e)
        }
    }
}
