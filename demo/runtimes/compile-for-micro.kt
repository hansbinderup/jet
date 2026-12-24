import io.github.hansbinderup.jet.JetBytecode
import io.github.hansbinderup.jet.JetException
import io.github.hansbinderup.jet.JetTarget
import java.io.File

fun main() {
    // Compile on the server or in the app; devices load the file with microjet_load_bytecode.
    val rules = File("shipping.jet.json").readText()
    val bytes = JetBytecode.toBytecode(rules)
    File("shipping.jetb").writeBytes(bytes)
    println("shipping.jetb: ${bytes.size} bytes")  // shipping.jetb: 372 bytes

    // Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
    try {
        JetBytecode.toBytecode(rules, target = JetTarget.NUMERIC)
    } catch (e: JetException) {
        println("${e.code}: ${e.message}")  // unsupported: the target has no strings ...
    }
}
