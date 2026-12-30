# Jet for Swift and iOS

A single Swift file, `Jet.swift`, packaged as the Swift package `Jet`. It has no
dependencies beyond Foundation, and runs on iOS 13+, macOS 10.15+, tvOS 13+,
watchOS 6+, visionOS and Linux, so the app and a Swift backend can evaluate the
same rules. Swift 5.9+ (Xcode 15), including Swift 6 language mode.

## Install

In Xcode, choose **File > Add Package Dependencies** and enter
`https://github.com/hansbinderup/jet`. In a `Package.swift`:

```swift
dependencies: [
    .package(url: "https://github.com/hansbinderup/jet", from: "0.8.0"), // x-release-please-version
],
targets: [
    .target(name: "MyApp", dependencies: [.product(name: "Jet", package: "jet")]),
]
```

```swift
import Jet
```

Without the package, download
[`Jet.swift`](https://github.com/hansbinderup/jet/releases/latest/download/Jet.swift)
from the latest release and add it to your project; there is nothing to import then.

## Load and evaluate

```swift
// Load once: parses and type-checks the rules.
let rules = try JetProgram(String(contentsOf: url, encoding: .utf8))   // throws JetError

// Evaluate as often as you like. Throws JetRuntimeError on bad inputs.
let outputs = try rules.evaluate(["orders": [], "country": "DK"])
print(outputs)                          // {"fee":39,"total":0.0}
let fee = outputs["fee"]?.intValue      // 39
```

> [!WARNING]
> `JetProgram(...)` throws `JetError` if the rule is broken, and `evaluate` throws
> `JetRuntimeError` if the inputs are bad. [Errors](#errors) shows how to catch both.

`rules.inputNames` and `rules.outputNames` list what the program expects and
returns. A loaded `JetProgram` never changes and is `Sendable`, so you can hand it
to other tasks and actors and evaluate on many threads at once.

### In an iOS app

Ship a rule in the app's bundle so it works offline from the first start, and
replace it when you download a newer one:

```swift
let url = Bundle.main.url(forResource: "shipping.jet", withExtension: "json")!
let rules = try JetProgram(String(contentsOf: url, encoding: .utf8))   // throws JetError
```

Evaluating does no I/O and is fast enough for the main thread: a small rule
takes microseconds. The deepest rule Jet allows fits in the 512 KB stack of a
background thread.

## Values

Inputs and outputs are a `JetObject`, an ordered dictionary of `JetValue`s. A
`JetValue` is an enum with a case for each kind of JSON value. Write one as a
literal, or wrap a variable in its case:

```swift
var inputs: JetObject = ["country": "DK", "orders": [["price": 120.5, "qty": 2]]]
inputs["is_member"] = .bool(user.isMember)
inputs["note"] = .null                          // nil would remove "note"

let outputs = try rules.evaluate(inputs)        // throws JetRuntimeError
outputs["total"]?.doubleValue                   // Double?
outputs["items"]?[0]?["name"]?.stringValue      // String?
```

| Jet | In | Out |
|---|---|---|
| `bool` | `.bool` | `.bool` |
| `int` | `.int`, or a `.double` that holds a whole number | `.int` (an `Int64`) |
| `double` | `.double` or `.int` | `.double` |
| `string` | `.string` | `.string` |
| `list<T>` | `.list` | `.list` |
| record | `.object` with the declared fields | `.object`, in declaration order |
| `json` | any value, `.null` included | any value |

Inputs with a default (`"bool = false"`) may be left out. Strings compare and
count by Unicode code point, as in every Jet runtime, not by `Character` as in
Swift: `'👨‍👩‍👧'.length()` is 5. Integer overflow beyond 64 bits is an error.

## JSON in and out

If your inputs are JSON text already, pass the text. `json` turns any value into
JSON text, and `JetValue(json:)` parses it:

```swift
let outputs = try rules.evaluate(json: inputsJSON)   // throws JetRuntimeError
outputs.json                                         // {"fee":39,"total":0.0}
let value = try JetValue(json: text)                 // throws JetRuntimeError
```

A `double` output can be NaN or infinite (`0.0 / 0.0`); `json` writes those as
`null`, since JSON can't hold them.

`JetValue` and `JetObject` are `Codable`, so a rule or its inputs can be part of
a larger response:

```swift
struct Config: Decodable {
    let shippingRule: JetObject
}
let rules = try JetProgram(config.shippingRule)      // throws JetError
```

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Error | From | Means | What to do |
|---|---|---|---|
| `JetError` | `JetProgram(...)` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. In code, use the error's code: the texts can change in any release. |
| `JetRuntimeError` | `evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function threw | Fail this call only. The program is fine and can evaluate the next inputs. |

```swift
// Loading: the rule is wrong. Reject it and keep the version you have.
do {
    rules = try JetProgram(text)
} catch let error as JetError {
    report(error.message)   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
do {
    return try rules.evaluate(inputs)
} catch let error as JetRuntimeError {
    report(error.message)   // division by zero
}
```

Both have the message as their `localizedDescription` too.

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

## Validating rules in an editor

`JetProgram.validate` checks a program without throwing and returns every
problem, so a rule builder can underline them all at once. It takes the same
`functions` argument as the initializer.

```swift
let problems: [JetProblem] = JetProgram.validate(rulesJSON)   // empty when the rules are fine
// JetProblem(code: "unknown_field", message: "Order has no field 'qnty'", path: "steps.total",
//            line: 1, column: 29, hint: "did you mean 'qty'?")
```

A `JetError` thrown by the initializer has them all in `problems`. The codes are
listed in [SPEC.md](../../SPEC.md#validation). Columns count Unicode scalars.

## Your own functions

List them in a `JetFunctions` value and pass it when loading. Each one has a
name, a signature and a closure that takes the arguments as a list and returns a
value of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```swift
let functions = try JetFunctions([   // throws JetError
    "matches": ("string, string -> bool", { args in
        .bool(args[0].stringValue!.range(of: args[1].stringValue!, options: .regularExpression) != nil)
    }),
    "lookup": ("string -> json", { args in cache[args[0].stringValue!] ?? .null }),
])

let rules = try JetProgram(rulesJSON, functions: functions)   // throws JetError
```

Mistakes surface as early as they can:

* **When you register it:** `JetFunctions` checks the names and signatures. A name that is built into Jet, or a
  signature it can't read, is a `JetError` with the code `invalid_function`.
* **When a rule loads:** calls are checked against the signatures, so one with
  the wrong argument types is rejected before anything runs.
* **When a rule runs:** an error the function throws fails the call with a
  `JetRuntimeError`, which has the original in `cause`.

[Errors](#errors) shows how to handle both.

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

A closure always gets the number and types of arguments in its signature, so
unwrapping them with `!` is safe. To register one function at a time, use
`try functions.add(name, signature) { args in ... }`.

## Compiling rules for micro-jet

`JetBytecode.compile` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a backend, or an iPhone app over Bluetooth, can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is part of the package, in a file of its own. If you copy `Jet.swift` by
> hand, add `JetBytecode.swift` only to an app that compiles rules.

```swift
// For microjet_load_bytecode on the device
let bytes: [UInt8] = try JetBytecode.compile(rulesJSON)

// With host functions, and for a device built with fewer features
let small = try JetBytecode.compile(rulesJSON, functions: functions, target: .numeric)
```

* **Host functions:** pass them as the devices register them, with the same
  signatures. They are never called.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or a `JetTarget` with `doubles`, `strings`, `lists`, `dates` and `hostFunctions`.
* **Errors:** throws `JetError`, as loading does. The code is `unsupported`
  when the device can't run the rule: it uses a `json` value, or a feature the
  target leaves out, which the message names.
* **Release:** compile for the micro-jet release your devices run. They refuse
  bytecode from another one.

Every runtime writes the same bytes. [Bytecode](bytecode.md) covers loading them
on the device.

## Building from source

The file is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally you need
Swift 5.9 or newer (Xcode 15 or newer on a Mac):

```sh
npm run test:swift   # generate Jet.swift and run the conformance suite
```
