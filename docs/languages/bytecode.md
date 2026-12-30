# Bytecode: rules compiled for micro-jet

A device running [micro-jet](micro.md) can load a rule as **bytecode**: the
rule already checked and compiled on a server or in your build, so the device
skips the parser and the type checker. It loads 4 to 10 times faster in
less than half the memory, and a build that loads only bytecode
(`MICROJET_LOAD_JSON=0`) takes less than half the flash (see
[Size](micro.md#size)). Evaluating is the same either way, and so are the
inputs and outputs: JSON, or the typed setters and getters.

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
language it already uses. An app that only evaluates rules doesn't carry the
compiler: it sits in a module of its own, or in Dart the build leaves it out. And all of them write the same
bytes. Host functions and the target are optional in every runtime:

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

| | JavaScript | Python | C++ | C# | Rust | Kotlin | Swift | Dart |
|---|---|---|---|---|---|---|---|---|
| Compile | `toBytecode` | `to_bytecode` | `jet::to_bytecode` | `JetBytecode.ToBytecode` | `to_bytecode`, `to_bytecode_with` | `JetBytecode.toBytecode` | `JetBytecode.compile` | `JetBytecode.compile` |
| Presets | `Target.full`, `.numeric`, `.minimal` | `Target.FULL`, `.NUMERIC`, `.MINIMAL` | `jet::Target::full`, ... | `JetTarget.Full`, ... | `Target::FULL`, ... | `JetTarget.FULL`, ... | `.full`, ... | `JetTarget.full`, ... |
| Module | `@jet-lang/runtime/bytecode` | `jet_lang_runtime.bytecode` | `<jet/bytecode.hpp>` | `JetBytecode.cs` | the `bytecode` feature | `JetBytecode.kt` | `JetBytecode.swift` | the same library |

Pass the rule's JSON text where you can: the bytecode records its hash, and
numbers records and inputs in the order the text declares them. A target is a
preset or your own set of `doubles`, `strings`, `lists`, `dates` and
`host_functions`, matching the device's `MICROJET_*` flags. The default is the
full preset.

Compiling fails like loading for a rule with problems, and with the code
`unsupported` for one the device can't run: a `json` value, or a feature the
target leaves out, which the message names. So a device never gets bytecode
it would refuse.

Host functions are passed as the devices register them, with the same names
and signatures. They are never called while compiling: the bytecode records
each name and signature, and the device matches them when it loads.

The runtime guides have the details:
[JavaScript](javascript.md#compiling-rules-for-micro-jet),
[Python](python.md#compiling-rules-for-micro-jet),
[C++](cpp.md#compiling-rules-for-micro-jet),
[C#](csharp.md#compiling-rules-for-micro-jet),
[Rust](rust.md#compiling-rules-for-micro-jet),
[Kotlin](kotlin.md#compiling-rules-for-micro-jet),
[Swift](swift.md#compiling-rules-for-micro-jet) and
[Dart](dart.md#compiling-rules-for-micro-jet). On a host, C and C++ can also
compile with micro-jet itself: `microjet_compile` / `microjet::compile`.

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

Then evaluate exactly as with a rule loaded from JSON. `microjet_is_bytecode`
tells bytecode from JSON text, and `microjet_load_any` loads whichever it is
given, so a device can take both. A rule that calls host functions loads with
`microjet_load_bytecode_with`, passing the device's functions; loading fails
with `invalid_function` if one the rule calls is missing or has another
signature. On Zephyr, `CONFIG_JET_MICRO_LOAD_JSON=n` makes a build that loads
only bytecode.

Bytecode is tied to a micro-jet release: bytecode from another release, or
bytecode that needs a feature this build leaves out, fails to load with the
code `unsupported`. Recompile your rules when you update micro-jet.

## Checksum and verifier

Every file ends with a CRC-32 of the rest, so bytecode damaged on the way (a
broken download, a bad flash page) fails to load with `invalid_bytecode`.
Loading also checks that every index, slot and jump stays inside the program.

A checksum doesn't stop bytes made on purpose, or by a broken compiler, so
load bytecode only from a source you trust, as you would firmware: over TLS
from your own server, or signed. A device that takes bytecode from anywhere
else can build with `MICROJET_VERIFY=1` (`CONFIG_JET_MICRO_VERIFY=y` on
Zephyr, `"verify": true` in a [target file](../tools/jet-cli.md#a-target-file)). The loader then also checks the
type of every value on the stack, every jump and every loop, so any bytes that
load are safe to evaluate, like a JSON rule. It costs about 5 KB of flash, and
loading takes about three times as long.

## What's in a file

A `.jetb` file is a small header (the magic `JETB`, the format version, a
hash of micro-jet's operator table, the source hash and the Jet version), the
tables a device needs to talk to the outside world (record types, inputs with
their defaults, outputs and host functions, by name), the instructions, and
the CRC-32. Step names and expressions are gone, which is why a problem in a
rule shows up when you compile it, with its line and column, rather than on
the device. The format is in [SPEC.md](../../SPEC.md#10-bytecode-optional).
