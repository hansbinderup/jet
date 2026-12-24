import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProgram
import io.github.hansbinderup.jet.JetRuntimeException
import java.io.File

fun main() {
    // A broken rule fails when it loads, so it can be rejected on upload.
    try {
        JetProgram(File("typo.jet.json").readText())
    } catch (e: JetException) {
        println("rejected: ${e.message}")  // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A valid rule can still fail on bad input while it runs.
    val split = JetProgram(File("split.jet.json").readText())
    for (people in listOf(4, 0)) {
        try {
            println(JetJson.stringify(split.evaluate(mapOf("bill" to 100, "people" to people))))  // {"share":25}
        } catch (e: JetRuntimeException) {
            println("failed: ${e.message}")  // failed: division by zero
        }
    }
}
