# jet-lang-runtime for Kotlin, Java and Android

The JVM and Android runtime for [Jet](https://github.com/hansbinderup/jet):
readable, CEL-like rules written in JSON, loaded and type-checked at runtime.
No dependencies. Android 5+ (API 21), JVM 8+, Kotlin 2.0+.

```kotlin
dependencies {
    implementation("io.github.hansbinderup:jet-lang-runtime:0.8.0") // x-release-please-version
}
```

```kotlin
import io.github.hansbinderup.jet.JetProgram

// Throws JetException if the rule is broken.
val rules = JetProgram("""
    {
      "jet": "1",
      "inputs": { "total": "double", "is_member": "bool = false" },
      "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
      "outputs": ["fee"]
    }
""")

// Throws JetRuntimeException on bad inputs.
val outputs = rules.evaluate(mapOf("total" to 120))
println(outputs["fee"])  // 39
```

Both calls can throw. The guide's
[Errors](https://github.com/hansbinderup/jet/blob/main/docs/languages/kotlin.md#errors)
section shows how to catch them.

- [Kotlin guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/kotlin.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/#sandbox)

This package is generated from the Jet repository; report issues and send
changes there.
