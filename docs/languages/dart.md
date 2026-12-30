# Jet for Dart and Flutter

A single Dart library, [`jet_lang_runtime`](https://pub.dev/packages/jet_lang_runtime)
on pub.dev. It is pure Dart with no
dependencies, so it runs everywhere Flutter does: Android, iOS, macOS, Windows,
Linux and the web, where it works compiled to JavaScript and to WebAssembly. A
Dart backend can evaluate the same rules with the same package. Dart 3.0+,
Flutter 3.10+.

## Install

```sh
flutter pub add jet_lang_runtime   # or, without Flutter: dart pub add jet_lang_runtime
```

```dart
import 'package:jet_lang_runtime/jet_lang_runtime.dart';
```

Without pub.dev, download
[`jet.dart`](https://github.com/hansbinderup/jet/releases/latest/download/jet.dart)
from the latest release, add it to your project and import that file.

## Load and evaluate

```dart
// Load once: parses and type-checks the rules.
final rules = JetProgram(File('shipping.jet.json').readAsStringSync());   // throws JetException

// Evaluate as often as you like. Inputs and outputs are maps.
// Throws JetRuntimeException on bad inputs.
final outputs = rules.evaluate({'orders': [], 'country': 'DK'});
print(outputs);                    // {fee: 39, total: 0.0}
final fee = outputs['fee'] as int;
```

> [!WARNING]
> `JetProgram(...)` throws `JetException` if the rule is broken, and `evaluate` throws
> `JetRuntimeException` if the inputs are bad. [Errors](#errors) shows how to catch both.

`rules.inputNames` and `rules.outputNames` list what the program expects and
returns.

### In a Flutter app

[Try the demo](https://hansbinderup.github.io/jet/flutter/): a shipping
fee that comes from a rule you can edit while it runs. Its code is in
[examples/flutter](../../examples/flutter/README.md).

Ship a rule as an asset so the app works offline from the first start, and
replace it when you download a newer one:

```yaml
# pubspec.yaml
flutter:
  assets:
    - assets/shipping.jet.json
```

```dart
import 'package:flutter/services.dart' show rootBundle;

final text = await rootBundle.loadString('assets/shipping.jet.json');
final rules = JetProgram(text);   // throws JetException
```

Load when the app starts or when a new rule arrives, and keep the program, for
example in a repository or a provider. Don't load in `build`. Evaluating does no
I/O and a small rule takes microseconds, so it is fine in `build` or in a
`TextFormField` validator.

A loaded `JetProgram` never changes. For heavy work you can also load or
evaluate in another isolate, with `Isolate.run` or Flutter's `compute`.

## JSON in and out

Jet takes and returns what `dart:convert` does, so `jsonDecode` and
`jsonEncode` are all you need. If your inputs are JSON text already, pass the text:

```dart
final outputs = rules.evaluateText(inputsJson);   // throws JetRuntimeException
final json = jsonEncode(outputs);                 // {"fee":39,"total":0.0}
```

A rule that is part of a bigger JSON document can load from the decoded map:
`JetProgram.fromJson(config['shipping'])`.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Exception | From | Means | What to do |
|---|---|---|---|
| `JetException` | `JetProgram(...)`, `JetProgram.fromJson` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. In code, use the error's code: the texts can change in any release. |
| `JetRuntimeException` | `evaluate`, `evaluateText` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function threw | Fail this call only. The program is fine and can evaluate the next inputs. |

```dart
// Loading: the rule is wrong. Reject it and keep the version you have.
try {
  rules = JetProgram(text);
} on JetException catch (e) {
  report(e.message);   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
try {
  return rules.evaluate(inputs);
} on JetRuntimeException catch (e) {
  report(e.message);   // division by zero
}
```

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

## Validating rules in an editor

`JetProgram.validate` checks a program without throwing and returns every
problem, so a rule builder can underline them all at once. It takes the same
`functions` argument as the constructor. `JetProgram.validateJson` does the same for a
decoded map.

```dart
final List<JetProblem> problems = JetProgram.validate(rulesJson);   // empty when the rules are fine
for (final p in problems) {
  print('${p.path}:${p.line}:${p.column} ${p.code}: ${p.message} (${p.hint})');
}
// steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
```

A `JetException` thrown by the constructor carries the same fields plus
`problems`, the full list. The codes are listed in
[SPEC.md](../../SPEC.md#validation).

## Your own functions

Add them to a `JetFunctions` object and pass it when loading. Each one has a
name, a signature and a function that takes the arguments as a list and returns
a value of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```dart
final functions = JetFunctions()   // add throws JetException, see Errors
  ..add('matches', 'string, string -> bool', (args) => RegExp(args[1] as String).hasMatch(args[0] as String))
  ..add('lookup', 'string -> json', (args) => cache[args[0]]);

final rules = JetProgram(rulesJson, functions: functions);
```

Mistakes surface as early as they can:

* **When you register it:** `add` checks the name and the signature. A name that is built into Jet, or a
  signature it can't read, is a `JetException` with the code `invalid_function`.
* **When a rule loads:** calls are checked against the signatures, so one with
  the wrong argument types is rejected before anything runs.
* **When a rule runs:** a function that throws fails the call with a `JetRuntimeException`.

[Errors](#errors) shows how to handle both.

> [!NOTE]
> Functions are synchronous. `await` remote data before you call `evaluate`, and
> hand it to the rules as a `json` input.

## Compiling rules for micro-jet

`JetBytecode.compile` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a backend or a phone app can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is part of the same library, and Dart leaves it out of an app that
> doesn't call it.

```dart
// For microjet_load_bytecode on the device
final Uint8List bytes = JetBytecode.compile(rulesJson);

// With host functions, and for a device built with fewer features
final small = JetBytecode.compile(rulesJson, functions: functions, target: JetTarget.numeric);
```

* **Host functions:** pass them as the devices register them, with the same
  signatures. They are never called.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or a `JetTarget` with `doubles`, `strings`, `lists`, `dates` and `hostFunctions`.
* **Errors:** throws `JetException`, as loading does. The code is `unsupported`
  when the device can't run the rule: it uses a `json` value, or a feature the
  target leaves out, which the message names.
* **Release:** compile for the micro-jet release your devices run. They refuse
  bytecode from another one.

Every runtime writes the same bytes. [Bytecode](bytecode.md) covers loading them
on the device.

## Types at the boundary

| Jet | In | Out |
|---|---|---|
| `bool` | `bool` | `bool` |
| `int` | a whole number, such as `3` or `3.0` | `int` |
| `double` | any number | `double` |
| `string` | `String` | `String` |
| `list<T>` | `List` | `List<Object?>` |
| record | `Map` with the declared fields | `Map<String, Object?>`, in declaration order |
| `json` | any of these, `null` included | the same, with whole numbers as `int` |

Inputs with a default (`"bool = false"`) may be left out. To get a typed list
from an output, use `cast`: `(outputs['names'] as List).cast<String>()`.

Strings count Unicode code points, as in every Jet runtime, so `'😀'.length()` is
1 although Dart stores it as two UTF-16 units. A `double` output can be NaN or
infinite (`0.0 / 0.0`), which `jsonEncode` refuses to write, since JSON can't
hold them.

Integers are 64 bits, and overflow is an error. Compiled to JavaScript, Dart's
numbers are JavaScript's, so there an integer can be at most 2^53 - 1 either way,
as in the JavaScript runtime, and a whole `double` prints and encodes without
the `.0`.

## Building from source

The file is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally you need
Dart 3.0 or newer (it comes with Flutter):

```sh
npm run test:dart       # generate jet.dart and run the conformance suite
npm run test:dart-web   # the same suite, compiled to JavaScript and to WebAssembly
```

or, without Node.js:

```sh
python3 generator/generate.py dart && dart conformance/dart/run.dart
```
