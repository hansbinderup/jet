import io.github.hansbinderup.jet.JetProgram
import java.io.File

fun main() {
    // validate never throws: it returns every problem, so an editor can mark them all.
    val problems = JetProgram.validate(File("typo.jet.json").readText())

    for (p in problems) println("${p.path}:${p.line}:${p.column} ${p.code}: ${p.message} (${p.hint})")
    // steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
    // steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
}
