# Jet for Kotlin, Java and Android

A single Kotlin file, `Jet.kt`, packaged as
[`jet-lang-runtime`](https://central.sonatype.com/artifact/io.github.hansbinderup/jet-lang-runtime)
on Maven Central.
It has no dependencies beyond the Kotlin standard library, and runs on Android
5+ (API 21) and JVM 8+, so the app and a Kotlin or Java backend can evaluate the
same rules with the same package. Kotlin 2.0+.

## Install

```kotlin
// build.gradle.kts
dependencies {
    implementation("io.github.hansbinderup:jet-lang-runtime:1.0.1") // x-release-please-version
}
```

```kotlin
import io.github.hansbinderup.jet.JetProgram
```

Without Maven Central, download
[`Jet.kt`](https://github.com/hansbinderup/jet/releases/latest/download/Jet.kt)
from the latest release and add it to your project. On Android there is
nothing to add to the manifest or the R8 rules.

## Load and evaluate

```kotlin
// Load once: parses and type-checks the rules.
val rules = JetProgram(File("shipping.jet.json").readText())   // throws JetException

// Evaluate as often as you like. Inputs are a Map (or JSON text), outputs a Map.
// Throws JetRuntimeException on bad inputs.
val outputs = rules.evaluate(mapOf("orders" to emptyList<Any>(), "country" to "DK"))
println(outputs)                    // {fee=39, total=0.0}
val fee = outputs["fee"] as Long
```

> [!WARNING]
> `JetProgram(...)` throws `JetException` if the rule is broken, and `evaluate` throws
> `JetRuntimeException` if the inputs are bad. [Errors](#errors) shows how to catch both.

`rules.inputNames` and `rules.outputNames` list what the program expects and
returns. A loaded `JetProgram` never changes, so one instance can evaluate on
many threads at once.

### In an Android app

Ship a rule in `assets/` so the app works offline from the first start, and
replace it when you download a newer one:

```kotlin
val text = context.assets.open("shipping.jet.json").bufferedReader().use { it.readText() }
val rules = JetProgram(text)   // throws JetException
```

Loading and evaluating do no I/O. Load on a background dispatcher and keep the
program, for example in a repository or view model.

## JSON in and out

Jet takes and returns plain Kotlin values, so it works with any JSON library.
If your inputs are JSON text already, pass the text: `rules.evaluate(inputsJson)`.

`JetJson` is a small JSON reader and writer for apps that don't have one at hand:

```kotlin
val json: String = JetJson.stringify(rules.evaluate(inputsJson))   // {"fee":39,"total":0.0}
val value: Any? = JetJson.parse(json)                              // maps, lists and plain values
```

## Errors

Only loading and evaluating can fail. The other examples on this page leave the
handling out to stay short.

| Exception | From | Means | What to do |
|---|---|---|---|
| `JetException` | `JetProgram(...)` | The rule is wrong: bad syntax, an unknown name, a type mismatch | Reject the rule, report the message and keep the version you have |
| `JetRuntimeException` | `evaluate` | These inputs are wrong: one is missing, a division by zero, a host function threw | Fail this call only. The program is fine for the next one |

```kotlin
// Loading: the rule is wrong. Reject it and keep the version you have.
try {
    rules = JetProgram(text)
} catch (e: JetException) {
    report(e.message)   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
try {
    return rules.evaluate(inputs)
} catch (e: JetRuntimeException) {
    report(e.message)   // division by zero
}
```

In code, match on the error's `code`, not on its message, which can change in any
release. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) has a cache that keeps the old version when a new one
fails to load.

## Validating rules in an editor

`JetProgram.validate` checks a program without throwing and returns every
problem, so a rule builder can underline them all at once. It takes the same
`functions` argument as the constructor.

```kotlin
val problems: List<JetProblem> = JetProgram.validate(rulesJson)   // empty when the rules are fine
// JetProblem(code=unknown_field, message=Order has no field 'qnty', path=steps.total,
//            line=1, column=29, hint=did you mean 'qty'?)
```

A `JetException` thrown by the constructor carries the same fields plus
`problems`, the full list. [Problem codes](../../SPEC.md#problem-codes)
lists the codes.

## Your own functions

Add them to a `JetFunctions` object and pass it when loading. Each one has a
name, a signature and a lambda that takes the arguments as a list and returns a
value of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```kotlin
val functions = JetFunctions()   // add throws JetException, see Errors
    .add("matches", "string, string -> bool") { args -> Regex(args[1] as String).containsMatchIn(args[0] as String) }
    .add("lookup", "string -> json") { args -> cache[args[0] as String] }

val rules = JetProgram(rulesJson, functions)
```

| When | What fails | You get |
|---|---|---|
| You register it (`add`) | A name built into Jet, or a signature it can't read | `JetException`, `invalid_function` |
| A rule loads | A call with the wrong argument types | `JetException` |
| A rule runs | The function threw | `JetRuntimeException` |

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

## From Java

```java
import io.github.hansbinderup.jet.*;

JetFunctions functions = new JetFunctions()
    .add("twice", "int -> int", args -> (Long) args.get(0) * 2);   // throws JetException
JetProgram rules = new JetProgram(rulesJson, functions);           // throws JetException
Map<String, Object> outputs = rules.evaluate(Map.of("n", 20));     // throws JetRuntimeException
```

Both exceptions are unchecked, so the compiler doesn't remind you to catch them.

## Compiling rules for micro-jet

`JetBytecode.toBytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a backend or a phone app can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is part of the package, in a file of its own. If you copy `Jet.kt` by
> hand, add `JetBytecode.kt` only to an app that compiles rules.

```kotlin
// For microjet_load_bytecode on the device
val bytes: ByteArray = JetBytecode.toBytecode(rulesJson)

// With host functions, and for a device built with fewer features
val small = JetBytecode.toBytecode(rulesJson, functions, JetTarget.NUMERIC)
```

The **target** is the micro-jet build of your devices. Use a preset (full, the
default, numeric or minimal) or one with changes, such as
`JetTarget.FULL.toBuilder().apply { strings = false }.build()`.

[Bytecode](bytecode.md) covers the rest: host functions, errors, and loading on the
device.

## Types at the boundary

| Jet | In | Out |
|---|---|---|
| `bool` | `Boolean` | `Boolean` |
| `int` | a whole number, such as `3`, `3L` or `3.0` | `Long` |
| `double` | any number | `Double` |
| `string` | `String` | `String` |
| `list<T>` | `List` | `List` |
| record | `Map` with the declared fields | `Map`, in declaration order |
| `json` | any of these, `null` included | the same, with whole numbers as `Long` |

* Inputs with a default (`"bool = false"`) may be left out.
* Strings count Unicode code points, so `'😀'.length()` is 1, not its 2 UTF-16
  units.
* An `int` that overflows 64 bits is an error.
* A `double` can be NaN or infinite (`0.0 / 0.0`). JSON can't hold that, so
  `JetJson.stringify` writes `null`.
