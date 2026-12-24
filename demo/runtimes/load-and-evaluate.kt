import io.github.hansbinderup.jet.JetJson
import io.github.hansbinderup.jet.JetProgram
import java.io.File

fun main() {
    // Load once: parses and type-checks the rule. On Android, read the text from assets or a download.
    val rules = JetProgram(File("shipping.jet.json").readText())  // throws JetException: see Handle errors

    // Evaluate as often as you like. Each call throws JetRuntimeException on bad inputs.
    val basket = listOf(mapOf("price" to 120.5, "qty" to 2), mapOf("price" to 30, "qty" to 1))

    val sweden = rules.evaluate(mapOf("orders" to basket, "country" to "SE"))
    println(JetJson.stringify(sweden))  // {"fee":39,"total":271.0}

    val member = rules.evaluate(mapOf("orders" to basket, "country" to "US", "is_member" to true))
    println(JetJson.stringify(member))  // {"fee":0,"total":271.0}
}
