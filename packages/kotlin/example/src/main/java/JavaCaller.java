import io.github.hansbinderup.jet.JetBytecode;
import io.github.hansbinderup.jet.JetFunction;
import io.github.hansbinderup.jet.JetProgram;
import java.util.Collections;
import java.util.Map;

/** The same API from Java. */
class JavaCaller {
    static void check() {
        String text = "{\"jet\": \"0.1\", \"inputs\": {\"n\": \"int\"}, \"steps\": {\"a\": \"n.twice() + 1\"}, \"outputs\": [\"a\"]}";
        Map<String, JetFunction> functions = Collections.singletonMap("twice", new JetFunction("int -> int", args -> (Long) args.get(0) * 2));
        Map<String, Object> outputs = new JetProgram(text, functions).evaluate(Collections.singletonMap("n", 20));
        if (!outputs.get("a").equals(41L)) throw new AssertionError("unexpected " + outputs);
        if (!JetProgram.validate(text, functions).isEmpty()) throw new AssertionError("expected no problems");
        if (JetBytecode.toBytecode(text, functions).length == 0) throw new AssertionError("expected bytecode");
    }
}
