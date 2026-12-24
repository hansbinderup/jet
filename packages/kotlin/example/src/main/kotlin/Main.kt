// A tiny app that uses the built package, run by CI to check it installs and works.
import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProgram

fun main() {
    val rules = JetProgram("""
        {
          "jet": "${JetProgram.VERSION}",
          "inputs": { "total": "double", "is_member": "bool = false" },
          "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
          "outputs": ["fee"]
        }
    """)
    val outputs = rules.evaluate(mapOf("total" to 120))
    check(outputs == mapOf("fee" to 39L)) { "unexpected $outputs" }

    val problems = JetProgram.validate("""{"jet": "${JetProgram.VERSION}", "steps": {"a": "b + 1"}, "outputs": ["a"]}""")
    check(problems.single().code == "unknown_name") { "expected unknown_name, got $problems" }

    try {
        JetProgram("{")
        error("expected a JetException")
    } catch (_: JetException) {
    }

    JavaCaller.check()
    println("jet-lang-runtime (Kotlin) package OK ${JetJson.stringify(outputs)}")
}
