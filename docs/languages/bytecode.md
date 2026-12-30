# Bytecode: rules compiled for micro-jet

A device running [micro-jet](micro.md) can load a rule as **bytecode**: the
rule already checked and compiled on a server or in your build, so the device
skips the parser and the type checker.

* It loads 4 to 10 times faster, in less than half the memory.
* A build that loads only bytecode (`MICROJET_LOAD_JSON=0`) takes less than half
  the flash (see [Size](micro.md#size)).
* Evaluating is the same either way, and so are the inputs and outputs: JSON, or
  the typed setters and getters.

The JSON rule stays the source, and the bytecode carries a hash of it, so you
can always find the rule a file came from. Bytecode is only for micro-jet:
the other runtimes load the JSON.

![Two ways onto the device: send the rule's JSON as it is, and micro-jet parses and type checks it on the device; or compile it ahead of time with jet-cli, to_bytecode or in the browser, and the device only loads and evaluates it, in half the flash.](../assets/micro-bytecode.svg)

There are three places to compile, and all of them write the same bytes:

| Where | How | Fits |
|---|---|---|
| Your browser | The [Compile to bytecode](https://hansbinderup.github.io/jet/#micro/bytecode) panel in the micro-jet view | Trying it: pick a rule and a build, see the bytes, download them or copy a C array |
| The command line | [`jet-cli`](../tools/jet-cli.md) | Rules that ship with the firmware, or a build step in CI |
| Your server | `to_bytecode` in [any runtime](#compile-from-your-server) | Rules that change while devices run, sent over the air |

## Compile on the command line

[`jet-cli`](../tools/jet-cli.md) checks a rule with the Rust runtime and
writes its bytecode. [Install it](../tools/jet-cli.md#install) for Linux, macOS
or Windows, then:

```sh
jet-cli compile shipping.jet.json        # writes shipping.jetb
```

For a device built with fewer features, or one that registers host
functions, describe it once in a [target file](../tools/jet-cli.md#a-target-file),
`jet.target.json`. Then `jet-cli validate` checks every rule against it,
`jet-cli build` compiles them all, and `jet-cli config-header` writes the
device's `MICROJET_*` flags, so the firmware and the compiler can't disagree.
The [jet-cli page](../tools/jet-cli.md) has every command and option.

## Compile from your server

Every Jet runtime can compile, so a server sends devices bytecode in the
language it already uses, and all of them write the same bytes. The host
functions and the target are optional:

```js tab
import { toBytecode, Target } from "@jet-lang/runtime/bytecode";

const bytes = toBytecode(rulesJson);                                   // a Uint8Array
const small = toBytecode(rulesJson, { target: Target.numeric });
const calls = toBytecode(rulesJson, { functions, target: Target.numeric });
```

<details>
<summary>Python, C++, C#, Rust, Kotlin, Swift and Dart</summary>

```python tab
from jet_lang_runtime.bytecode import to_bytecode, Target

data = to_bytecode(rules_json)                                         # bytes
small = to_bytecode(rules_json, target=Target.NUMERIC)
calls = to_bytecode(rules_json, functions, target=Target.NUMERIC)
```

```cpp tab
#include <jet/bytecode.hpp>

std::vector<std::uint8_t> bytes = jet::to_bytecode(rules_text);
auto small = jet::to_bytecode(rules_text, jet::Target::numeric);
auto calls = jet::to_bytecode(rules_text, functions, jet::Target::numeric);
```

```csharp tab
using Jet;

byte[] bytes = JetBytecode.ToBytecode(rulesJson);
byte[] small = JetBytecode.ToBytecode(rulesJson, target: JetTarget.Numeric);
byte[] calls = JetBytecode.ToBytecode(rulesJson, functions, JetTarget.Numeric);
```

```rust tab
// Cargo.toml: jet-lang-runtime = { version = "...", features = ["bytecode"] }
use jet_lang_runtime::{to_bytecode, to_bytecode_with, BytecodeOptions, Target};

let bytes = to_bytecode(&rules_json)?;                                 // Vec<u8>
let small = to_bytecode_with(&rules_json, &BytecodeOptions { target: Target::NUMERIC, ..Default::default() })?;
let calls = to_bytecode_with(&rules_json, &BytecodeOptions { functions: Some(&functions), target: Target::NUMERIC })?;
```

```kotlin tab
import io.github.hansbinderup.jet.JetBytecode
import io.github.hansbinderup.jet.JetTarget

val bytes = JetBytecode.toBytecode(rulesJson)                          // a ByteArray
val small = JetBytecode.toBytecode(rulesJson, target = JetTarget.NUMERIC)
val calls = JetBytecode.toBytecode(rulesJson, functions, JetTarget.NUMERIC)
```

```swift tab
import Jet

let bytes = try JetBytecode.compile(rulesJSON)                         // [UInt8]
let small = try JetBytecode.compile(rulesJSON, target: .numeric)
let calls = try JetBytecode.compile(rulesJSON, functions: functions, target: .numeric)
```

```dart tab
import 'package:jet_lang_runtime/jet_lang_runtime.dart';

final bytes = JetBytecode.compile(rulesJson);                          // a Uint8List
final small = JetBytecode.compile(rulesJson, target: JetTarget.numeric);
final calls = JetBytecode.compile(rulesJson, functions: functions, target: JetTarget.numeric);
```

</details>

> [!NOTE]
> The compiler is kept apart from the rest of the runtime, so an app that only
> evaluates rules doesn't carry it.

| Language | Compile with | Comes from |
|---|---|---|
| [JavaScript](javascript.md#compiling-rules-for-micro-jet) | `toBytecode` | the module `@jet-lang/runtime/bytecode` |
| [Python](python.md#compiling-rules-for-micro-jet) | `to_bytecode` | the module `jet_lang_runtime.bytecode` |
| [C++](cpp.md#compiling-rules-for-micro-jet) | `jet::to_bytecode` | the header `<jet/bytecode.hpp>` |
| [C#](csharp.md#compiling-rules-for-micro-jet) | `JetBytecode.ToBytecode` | the package, or `JetBytecode.cs` |
| [Rust](rust.md#compiling-rules-for-micro-jet) | `to_bytecode`, `to_bytecode_with` | the crate's `bytecode` feature |
| [Kotlin](kotlin.md#compiling-rules-for-micro-jet) | `JetBytecode.toBytecode` | the package, or `JetBytecode.kt` |
| [Swift](swift.md#compiling-rules-for-micro-jet) | `JetBytecode.compile` | the package, or `JetBytecode.swift` |
| [Dart](dart.md#compiling-rules-for-micro-jet) | `JetBytecode.compile` | the same library: the build leaves it out if unused |
| C and C++, on a host | `microjet_compile`, `microjet::compile` | [micro-jet](micro.md) itself |

* **Rule:** pass the JSON text where you can. The bytecode records its hash, and
  numbers records and inputs in the order the text declares them.
* **Target:** full (the default), numeric, minimal, or your own set of
  `doubles`, `strings`, `lists`, `dates` and `host_functions`, matching the
  device's `MICROJET_*` flags.
* **Host functions:** pass them as the devices register them. They are never
  called while compiling: the bytecode records each name and signature, and the
  device matches them when it loads.
* **Errors:** a rule with problems fails as it does when loading. One the device
  can't run, because of a `json` value or a feature the target leaves out,
  fails with the code `unsupported`. So a device never gets bytecode it would
  refuse.

## Load on the device

```c tab
static unsigned char buf[4096];
microjet_program prog;
microjet_problem problem;
if (microjet_load_bytecode(&prog, bytes, len, buf, sizeof buf, &problem) != MICROJET_OK) {
    /* keep the rule you have; problem.code says why */
}
```

```cpp tab
auto prog = microjet::from_bytecode(bytes, len, buf);
```

Then evaluate exactly as with a rule loaded from JSON.

| To | Use |
|---|---|
| Tell bytecode from JSON text | `microjet_is_bytecode` |
| Load whichever of the two arrives | `microjet_load_any` |
| Load a rule that calls host functions | `microjet_load_bytecode_with`, with the device's functions. It fails with `invalid_function` if one the rule calls is missing or has another signature |
| Build for bytecode only, on Zephyr | `CONFIG_JET_MICRO_LOAD_JSON=n` |

> [!WARNING]
> Bytecode is tied to a micro-jet release. Recompile your rules when you update
> micro-jet: bytecode from another release, or that needs a feature this build
> leaves out, fails to load with the code `unsupported`.

## Checksum and verifier

Every file ends with a CRC-32 of the rest, so bytecode damaged on the way (a
broken download, a bad flash page) fails to load with `invalid_bytecode`.
Loading also checks that every index, slot and jump stays inside the program.

> [!WARNING]
> A checksum doesn't stop bytes made on purpose, or by a broken compiler. Load
> bytecode only from a source you trust, as you would firmware: over TLS from
> your own server, or signed.

A device that takes bytecode from anywhere else can build with the verifier. The
loader then also checks the type of every value on the stack, every jump and
every loop, so any bytes that load are safe to evaluate, like a JSON rule. It
costs about 5 KB of flash, and loading takes about three times as long.

| Build | Turn the verifier on with |
|---|---|
| C or C++ | `MICROJET_VERIFY=1` |
| Zephyr | `CONFIG_JET_MICRO_VERIFY=y` |
| A [target file](../tools/jet-cli.md#a-target-file) | `"verify": true` |

## What's in a file

| Part | Holds |
|---|---|
| Header | the magic `JETB`, the format version, a hash of micro-jet's operator table, the source hash and the Jet version |
| Tables | what a device needs to talk to the outside world, by name: record types, inputs with their defaults, outputs and host functions |
| Code | the instructions |
| Checksum | a CRC-32 of the rest |

Step names and expressions are gone. That is why a problem in a rule shows up
when you compile it, with its line and column, rather than on the device. The
format is in [SPEC.md](../../SPEC.md#10-bytecode-optional).
