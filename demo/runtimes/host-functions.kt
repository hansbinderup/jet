import io.github.hansbinderup.jet.JetFunction
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProgram
import java.io.File

fun main() {
    // The app supplies matches(text, regex). Arguments arrive as a list.
    val functions = mapOf(
        "matches" to JetFunction("string, string -> bool") { args -> Regex(args[1] as String).containsMatchIn(args[0] as String) },
    )

    // Signatures are checked when the rule loads, before anything runs: a mismatch
    // is a load error, like any other mistake in the rule (see Handle errors).
    val rules = JetProgram(File("signup.jet.json").readText(), functions)

    val ok = rules.evaluate(mapOf("email" to " Ada@Example.com ", "username" to "ada_l"))
    println(JetJson.stringify(ok))   // {"valid":true,"email_ok":true,"username_ok":true}

    val bad = rules.evaluate(mapOf("email" to "ada@example", "username" to "Ada L"))
    println(JetJson.stringify(bad))  // {"valid":false,"email_ok":false,"username_ok":false}
}
